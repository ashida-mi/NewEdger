#ifndef LENS_DATA_HANDLER_H
#define LENS_DATA_HANDLER_H

#include <QPoint>
#include <QRectF>
#include <QMap>
#include "../global.h"
#include "../utils/lensdatahandler3d.h"

#define DATA_2D LensDataHandler::instance()

/**
 * LensDataHandler class processes the vca_text input and extracts lens polar and Cartesian coordinates.
 */
class LensDataHandler
{
//    static LensDataHandler *m_pInstance;

    /**
     * Constructor that takes vcaText.
     *
     * @param vca_text The text data containing lens information.
     */
    LensDataHandler(const QString &vcaText);

    QVector<int> readLensPolarCoords(const QStringList& lines);

    /**
     * Processes vca_text to generate polar data.
     *
     * Splits the text based on markers and extracts the right and left lens polar data.
     *
     * @return void
     */
    void extractPolarData();
    /**
     * Processes the data and returns initial Cartesian coordinates for both right and left lenses.
     *
     * @return void
     */
    void refineCoords();
    /**
     * Converts polar data to Cartesian (x,y) coordinates.
     *
     * @param polar_data Vector of polar data.
     * @return A pair of vectors: x and y coordinates.
     */
    QPair<QVector<double>, QVector<double>> convertPolarToXYCoords(const QVector<int> &polarCoords);

public:
    static LensDataHandler *m_pInstance; //別クラスからアクセスできるようにパブリックにした
    static LensDataHandler *instance();

    static void loadNewData(QString vcaText);
    /**
     * Adjusts dimensions based on given area parameters.
     *
     * If polar_data is provided (non-empty), then it adds the "up" value from incread_area
     * to each element of polar_data, prints the first 20 elements, and converts the updated
     * polar data into Cartesian coordinates.
     * Otherwise, if x and y are provided (both non-empty), it modifies them based on the
     * provided incread_area dictionary.
     *
     * @param incread_area A map containing dimension adjustments ("up", "left", "right", "down").
     * @param x Optional vector of x-coordinates (default empty).
     * @param y Optional vector of y-coordinates (default empty).
     * @param polar_data Optional vector of polar data (default empty).
     * @return A pair of vectors: the modified x and y coordinates.
     */
    QPair<QVector<double>, QVector<double>> getModifiedPoints(Side side, bool isUsingSavedData = false);
    QPair<QPoint, int> getModifiedLensCircle(Side side);

    void saveCurrentModifiedData(Side side);


private:
    QString vcaDataText;

public:
    QMap<QString, double> modifiedInfos[Side::RightAndLeft];

    QVector<int> orgPolarCoords[Side::RightAndLeft];
    QVector<int> lensFrameZ;

    QPair<QVector<double>, QVector<double>> lensXYCoords[Side::RightAndLeft];
    QRectF lensOrgArea[Side::RightAndLeft];
    QPair<QPoint, int> lensFrameCircle[Side::RightAndLeft];

    // Frame Config
    double ftHeights[Side::RightAndLeft];
    double pdHeights[Side::RightAndLeft];
    double epHeights[Side::RightAndLeft], epWidths[Side::RightAndLeft];
    double pupilDistances[Side::RightAndLeft];
    double pupilTotalDistance;
    double FPD;
    double DBL;

    //カーブ、周長、ラップ角を追加 20251020
    double FCRV_R;
    double FCRV_L;
    double CIRC_R;
    double CIRC_L;
    double ZTILT_R;
    double ZTILT_L;
};

#endif // LENS_DATA_HANDLER_H
