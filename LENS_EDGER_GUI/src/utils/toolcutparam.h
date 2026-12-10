#ifndef TOOLCUTPARAM_H
#define TOOLCUTPARAM_H
//=====================================================================
// ツール画面（砥石ごと・材質ごと）の加工条件を読むヘルパー
//   tools.json  records[].details.materials.<材質> に保存している
//   粗砥石      : "laps"  = [ {feed, volume_max, feed_soft, volume_max_soft}, ... ]  行数 = 周回数
//                 （古い "baxis_rpm" は読まない 2026-12-09）
//                 "lap_min_s" / "lap_max_s" / "lap_max_s_soft" = 1周の最短/最長(秒)、ソフトの最長
//                 "speed_level"(1-10) / "speed_a"(ms/mm3) / "speed_b" / "speed_m" = B軸速度（負荷→速度の式）
//   仕上げ      : "baxis_speed"(rpm), "feed"(mm/周)
//   鏡面        : "feed"(mm/周), "allowance"(mm), "times"(スパークアウト回数)
//   材質キー    : glass / plastic / pc / trivel / hi_index
//=====================================================================
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>
#include <vector>
#include "tooldb.h"
#include "../global.h"

//砥石番号(1-9) → ツール名（tools.json の toolName）
inline QString toolCutNameFromWheel(int wheelNo)
{
    static const QStringList names = {
        "Plastic Roughing", "Glass Roughing", "Finish: V bevel", "Finish: Flat",
        "Polish: V bevel", "Polish: Flat", "Groove", "Safety: Lower", "Safety: Upper" };
    return (wheelNo >= 1 && wheelNo <= names.size()) ? names[wheelNo - 1] : QString();
}

//ジョブの材質コード(GL/PL/PC/TR/HI) → tools.json の材質キー
inline QString toolCutMaterialKey(const QString& code)
{
    if (code == "GL") return "glass";
    if (code == "PL") return "plastic";
    if (code == "PC") return "pc";
    if (code == "TR") return "trivel";
    return "hi_index";
}

inline QJsonObject toolCutMaterial(int wheelNo, const QString& matCode)
{
    QJsonObject details = TOOL_DB->getToolDetails(toolCutNameFromWheel(wheelNo));
    return details["materials"].toObject()[toolCutMaterialKey(matCode)].toObject();
}

//粗: 1周ぶんの条件（0 = 自動）
//  B軸速度は周回ごとではなく材質ごとの toolCutRoughSpeed() で決める（rpm の列は 2026-12-09 に廃止）
struct RoughLapParam {
    double feedMm;  //切込み量(mm/周)
    double volMax;  //1点(B軸1/1000回転)で削る体積の上限(mm3)
};

//粗砥石の周回ごとの条件。ツール画面で設定していなければ false（今までの設定画面の値を使う）
//  1行だけで 0,0,0 のときも未設定あつかい（ダイアログを開いてOKしただけで1周に固定されないように）
//  2行以上なら全部0でも「その回数で自動」
//  React版の古い形式 "stages" = [ {feed, volume_max} ] も読む（baxis_speed / baxis_rpm は無視）
inline bool toolCutRoughLaps(int wheelNo, const QString& matCode, std::vector<RoughLapParam>& out)
{
    out.clear();
    QJsonObject m = toolCutMaterial(wheelNo, matCode);
    QJsonArray laps = m["laps"].toArray();
    const bool oldStages = laps.isEmpty();
    if (oldStages) laps = m["stages"].toArray();
    bool any = false;
    for (const QJsonValue& v : laps) {
        QJsonObject o = v.toObject();
        RoughLapParam p { o["feed"].toDouble(), o["volume_max"].toDouble() };
        //ソフトモード: feed_soft / volume_max_soft が 0 より大きければそちら（0 = 通常と同じ）
        if (Global::softType == "Soft") {
            if (o["feed_soft"].toDouble() > 0) p.feedMm = o["feed_soft"].toDouble();
            if (o["volume_max_soft"].toDouble() > 0) p.volMax = o["volume_max_soft"].toDouble();
        }
        if (p.feedMm < 0) p.feedMm = 0;
        if (p.volMax < 0) p.volMax = 0;
        if (p.feedMm > 0 || p.volMax > 0) any = true;
        out.push_back(p);
    }
    if (out.size() == 1 && !any) out.clear();
    return !out.empty();
}

//粗: 1周の最短・最長時間(ms)（ツール画面 粗のダイアログの Lap time。材質ごと。0 = 制限なし）
//  ソフトモードで lap_max_s_soft > 0 ならそれを最長に使う
inline void toolCutRoughLapLimits(int wheelNo, const QString& matCode, int& lapMinMs, int& lapMaxMs)
{
    QJsonObject m = toolCutMaterial(wheelNo, matCode);
    double maxS = m["lap_max_s"].toDouble();
    const double minS = m["lap_min_s"].toDouble();
    if (Global::softType == "Soft" && m["lap_max_s_soft"].toDouble() > 0) maxS = m["lap_max_s_soft"].toDouble();
    lapMaxMs = (maxS > 0) ? (int)(maxS * 1000.0 + 0.5) : 0;
    lapMinMs = (minS > 0) ? (int)(minS * 1000.0 + 0.5) : 0;
}

//粗: B軸速度（負荷 → 1点の時間）の式のパラメータ。材質ごと（ツール画面 粗のダイアログ）
//  負荷   L = vm × (r / 25mm)^m          vm: 1点(B軸1/1000回転)で削る体積(mm3)、r: B軸中心から削る所までの距離
//  時間   T = a' × L^b  (ms)             a' = a × ROUGH_SPEED_STEP^(10 − level)
//  level : 1(一番遅い) ～ 10(一番速い = a そのもの)。0 = 10 あつかい
//  a     : 0 = 設定画面の速度係数から  a = 24.5 × (A/100)^B  （今までと同じ速さ）
//  b     : 0 = 1.0（直線。今までと同じ）
//  m     : 0 = モーメントなし（今までと同じ）
//  → 全部0なら今までとまったく同じ時間になる
#define ROUGH_SPEED_STEP 1.15   //1段階ごとの時間の倍率（段階1は段階10の約3.5倍の時間）
#define ROUGH_SPEED_R0_MM 25.0  //モーメントの基準の距離(mm)
struct RoughSpeedParam {
    int level;      //1-10（0 は 10）
    double a;       //ms/mm3（0 = 設定画面の速度係数から）
    double b;       //曲がり（0 = 1.0）
    double m;       //モーメントの効き（0 = なし）
};
inline void toolCutRoughSpeed(int wheelNo, const QString& matCode, RoughSpeedParam& out)
{
    QJsonObject mt = toolCutMaterial(wheelNo, matCode);
    out.level = (int)(mt["speed_level"].toDouble() + 0.5);
    out.a = mt["speed_a"].toDouble();
    out.b = mt["speed_b"].toDouble();
    out.m = mt["speed_m"].toDouble();
    if (out.level <= 0 || out.level > 10) out.level = 10;
    if (out.a < 0) out.a = 0;
    if (out.b <= 0) out.b = 1.0;
    if (out.m < 0) out.m = 0;
}

//仕上げ: B-Axis Speed/Feed、鏡面: Feed/Allowance/Times。全部0（未設定）なら false
struct FinishToolParam {
    double rpm;         //B軸回転速度(rpm) 仕上げのみ。0=今の速度計算
    double feedMm;      //1周の切込み(mm)
    double allowanceMm; //この砥石で削る量(mm)
    int times;          //スパークアウト（形どおりの位置で回す回数）
};
inline bool toolCutFinishParam(int wheelNo, const QString& matCode, FinishToolParam& out)
{
    QJsonObject m = toolCutMaterial(wheelNo, matCode);
    out.rpm = m["baxis_speed"].toDouble();
    if (out.rpm < 0) out.rpm = 0;
    out.feedMm = m["feed"].toDouble();
    out.allowanceMm = m["allowance"].toDouble();
    out.times = (int)(m["times"].toDouble() + 0.5);
    if (out.feedMm < 0) out.feedMm = 0;
    if (out.allowanceMm < 0) out.allowanceMm = 0;
    if (out.times < 0) out.times = 0;
    return (out.rpm > 0 || out.feedMm > 0 || out.allowanceMm > 0 || out.times > 0);
}

#endif // TOOLCUTPARAM_H
