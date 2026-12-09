#include "utils.h"

#include <math.h>
#include <QDebug>
#include <QTimer>
#include <QTime>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QWidget>

void waitForCondition(QObject* parent, std::function<bool()> condition, std::function<void()> onConditionMet, std::function<void()> onMaxWaited,
                      int checkIntervalMs /*= 500*/, int maxWaitMs /*= -1*/, bool runConditionOnMaxWait /*= true*/, const QString& label) {
    if (!parent || !condition || !onConditionMet) {
        return;
    }

    if (condition()) {
        onConditionMet();
        qDebug() << "Called condition callback in" << "[" << label << "] without waiting" << "at" << QTime::currentTime().toString("hh:mm:ss.zzzz");
        return;
    }

    // Single timer for both periodic checks and max wait
    QTimer* timer = new QTimer(parent);
    int elapsedMs = 0;

    QObject::connect(timer, &QTimer::timeout, [=]() mutable {
        QString time = QTime::currentTime().toString("hh:mm:ss.zzzz");
        elapsedMs += checkIntervalMs;

    //  if (Global::isTestWithoutMecha) {
    //      qDebug() << "Checking condition for" << "[" << label << "]" << "at" << time;
    //  }
        qDebug() << "*";

        //条件クリアした時
        if (condition()) {
            timer->stop();
            timer->deleteLater();
            onConditionMet();
            qDebug() << "Called condition callback for" << "[" << label << "]" << "at" << time;
            return;
        }

        //タイムアウトしたとき
        if (maxWaitMs > 0 && elapsedMs >= maxWaitMs) {
            timer->stop();
            timer->deleteLater();

            if (Global::isTestWithoutMecha) {
                qDebug() << "Max-wait reached for" << "[" << label << "]" << "at" << time;
            }

            if (onMaxWaited) {
                onMaxWaited();
                qDebug() << "Condition Timeout:" << maxWaitMs << "ms" << "[" << label << "]";
            }

            if (runConditionOnMaxWait) {
                //qDebug() << "Called condition callback for" << "[" << label << "] in max wait" << "at" << time;
                onConditionMet();
            }
        }
    });

    timer->start(checkIntervalMs);
}

bool is_float(const QString &value)
{
    bool ok;
    value.toFloat(&ok);
    return ok;
}

/*
 * Converts pixels to millimeters.
*/
double pixels_to_mm(double pixels, double dpi/* = LCD_DPI*/)
{
    return pixels * 25.4 / dpi;
}

/*
* Converts millimeters to pixels.
*/
double mm_to_pixels(double mm, double dpi/* = LCD_DPI*/)
{
    return mm * dpi / 25.4;
}

// Implementation of scaled_mm_to_pixels for 100 times scaled mm
// polar data is expressed as scaled integer in vcaData.
// for example, R=2559 is 25.59 mm really.
double scaled_mm_to_pixels(double scaled_mm, double dpi/* = LCD_DPI*/)
{
    return mm_to_pixels(scaled_mm / 100, dpi);
}

QVector<int> interpolate_radii(const QVector<int> &original_radii, int target_length)
{
    /*
    Interpolates the given list of radii to match the target length (4800).
    Ensures original values are preserved.

    :param original_radii: List of int radii values.
    :param target_length: The desired length of the output list (default is 4800).
    :return: A new list of interpolated radii with the target length.
    */
    if (original_radii.size() >= target_length) {
        return QVector<int>(original_radii.begin(), original_radii.begin() + target_length);
    }

    // Original indices
    QVector<double> x = linspace(0, original_radii.size() - 1, original_radii.size());

    // Target indices (expanded to target_length points)
    QVector<double> x_interp = linspace(0, original_radii.size() - 1, target_length);

    // Convert original_radii to double vector for interpolation
    QVector<double> fp;
    for (double val : original_radii) {
        fp.push_back(static_cast<double>(val));
    }

    // Perform interpolation
    QVector<double> interpolated = np_interp(x_interp, x, fp);

    // Convert back to int list by rounding
    QVector<int> result;
    for (double val : interpolated) {
        result.push_back(static_cast<int>(std::round(val)));
    }
    return result;
}

double interp(double x, QVector<double> xp, QVector<double> fp)
{
    // Ensure xp and fp are of the same size
    if (xp.size() != fp.size() || xp.empty()) {
        throw std::invalid_argument("xp and fp must have the same non-zero size");
    }

    // Handle cases where x is out of bounds
    if (x <= xp.front())
        return fp.front();
    if (x >= xp.back())
        return fp.back();

    // Find the interval where x lies
    auto it = std::lower_bound(xp.begin(), xp.end(), x);
    int idx = std::distance(xp.begin(), it);

    double t = (x - xp[idx - 1]) / (xp[idx] - xp[idx - 1]);
    double y = fp[idx - 1] * (1 - t) + fp[idx] * t;
    return y;
}

QVector<double> translate_interp(QVector<double> pts, double minVal, double maxVal, double newMin, double newMax)
{
    QVector<double> range;
    range.append(minVal);
    range.append(maxVal);

    QVector<double> newRange;
    newRange.append(newMin);
    newRange.append(newMax);

    return np_interp(pts, range, newRange);
}

// Helper function: linspace, similar to numpy.linspace
QVector<double> linspace(double start, double end, std::size_t num)
{
    QVector<double> result;
    if (num == 0)
        return result;
    if (num == 1) {
        result.push_back(start);
        return result;
    }
    double step = (end - start) / (num - 1);
    for (std::size_t i = 0; i < num; i++) {
        result.push_back(start + step * i);
    }
    return result;
}

// Helper function: np_interp equivalent for 1D linear interpolation
QVector<double> np_interp(const QVector<double> &x, const QVector<double> &xp, const QVector<double> &fp)
{
    QVector<double> result;
    for (double xi : x) {
        // If xi is out of bounds, clamp it
        if (xi <= xp.front()) {
            result.push_back(fp.front());
        } else if (xi >= xp.back()) {
            result.push_back(fp.back());
        } else {
            // Find the interval xi is in
            auto it = std::upper_bound(xp.begin(), xp.end(), xi);
            std::size_t idx = std::distance(xp.begin(), it) - 1;
            double t = (xi - xp[idx]) / (xp[idx + 1] - xp[idx]);
            double yi = fp[idx] * (1 - t) + fp[idx + 1] * t;
            result.push_back(yi);
        }
    }
    return result;
}

int getSystemVolume()
{
    QProcess process;
    process.start("amixer", QStringList() << "get" << "Master");
    process.waitForFinished();

    QString output = process.readAllStandardOutput();

    QRegularExpression regex(R"(\[(\d+)%\])");
    QRegularExpressionMatch match = regex.match(output);

    if (match.hasMatch()) {
        int volume = match.captured(1).toInt();
        return volume;
    } else {
        qWarning() << "Failed to read volume from amixer output";
        return -1;
    }
}

int getBrightness()
{
    QFile file("/sys/class/backlight/rpi_backlight/brightness");
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to read brightness";
        return -1;
    }
    QByteArray data = file.readAll();
    file.close();
    return data.trimmed().toInt();
}

// Recursively sets visibility for all widgets in a layout and its nested layouts/widgets
void toggleLayoutVisible(QLayout* layout, bool visible)
{
    if (!layout) {
        return;
    }

    // Helper function to process nested layouts
    auto processLayout = [&](QLayout* currentLayout, bool vis, auto& processLayoutRef) -> void {
        if (!currentLayout) {
            return;
        }

        // Iterate through all items in the current layout
        for (int i = 0; i < currentLayout->count(); ++i) {
            QLayoutItem* item = currentLayout->itemAt(i);
            if (!item) {
                continue;
            }

            // Handle widget items
            if (QWidget* widget = item->widget()) {
                // Set visibility for the widget and all its descendants
                widget->setVisible(vis);
                // Find all descendant widgets (Qt 6 syntax)
                QList<QWidget*> childWidgets = widget->findChildren<QWidget*>();
                for (QWidget* child : childWidgets) {
                    child->setVisible(vis);
                }
            }

            // Handle nested layouts
            if (QLayout* nestedLayout = item->layout()) {
                processLayoutRef(nestedLayout, vis, processLayoutRef);
            }
        }
    };

    // Start recursive processing
    processLayout(layout, visible, processLayout);
}


QString jsonVal2Str(const QJsonValue& val, const QString& defaultVal)
{
    if (val.isNull() || val.isUndefined()) {
        return defaultVal;
    }
    QString sVal = val.toString();
    return sVal.isEmpty() ? defaultVal : sVal;
}

double jsonVal2Dbl(const QJsonValue& val, double defaultVal)
{
    if (val.isNull() || val.isUndefined()) {
        return defaultVal;
    }
    if (val.isDouble()) {
        return val.toDouble();
    }

    QString sVal = val.toString();
    return sVal.isEmpty() ? defaultVal : val.toDouble();
}
