#ifndef LENS_2D_VIEWER_H
#define LENS_2D_VIEWER_H


#include <qmath.h>

#include "../global.h"
#include "numpadpopup.h"

// typedef std::function<void (QList<QVariant>)> fn_on_click;
typedef std::function<void()> fn_void;
struct ClickableArea {
    int x;
    int y;
    int width;
    int height;
    fn_void callback;
    ClickableArea() {}
    ClickableArea(int tx, int ty, int tw, int th, fn_void tfn)
        : x(tx), y(ty), width(tw), height(th), callback(tfn) {
    }
};

class Lens2DViewer : public QLabel, public INumpadContext {
    Q_OBJECT

    NumpadPopup *numpad;

    QPixmap canvas;
    Side showSides = Side::None;
    ShowMode showMode = ShowMode::Undefined;

    QString activeEditModeCaller;
    QMap<QString, double> editModeValues;

    QList<ClickableArea> clickableAreas;
    bool clickableAreasInitialized = false;

    int sectionIndex = 0;
    double zoomFactor = 1.0;

public:
    Lens2DViewer(QWidget *parent = nullptr);
    ~Lens2DViewer();
    void setDisplayMode(ShowMode mode, Side sides = Side::RightAndLeft);
    void setDisplaySides(Side sides);
    void setSectionIndex(int);

    void drawView();
    QPixmap getPreview();

    // Implementation of INumpadContext
    void updateAdjustSize(double value) override;

    void initStatus(double zoomFactor = 1.0);

signals:
    void ftHeightUpdated(int, QPoint);
    void pdUpdated(QPoint, QPoint, QPoint);
    void dblUpdated(QPoint);
    void edgePositionSelected(int);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *ev);

private:
    // Method to initialize the canvas
    void initializeCanvas(int);

    // Drawing functions
    void drawPoint(QPainter& painter, const QPoint& pos, int size, QColor color);
    void drawLine(QPainter& painter, const QPoint& start, const QPoint& end, QColor color,
                  int thickness = 2, bool dotted = false, bool showArrows = false);
    void drawImage(QPainter& painter, const QPoint& pos, const QString &imagePath);
    void drawButton(QPainter& painter, const QPoint& pos, const QString& image_path, fn_void callback);
    void drawLabel(QPainter& painter, const QPoint& pos, const QString &text, QColor color, int fontSize);
    void drawArrowHead(QPainter& painter, QColor lineColor, int thickness, int arrowSize, int x, int y, double angle);
    void drawLensFrame(QPainter& painter, QVector<double> xs, QVector<double> ys, double width, double height,
                       double offsetX, double offsetY, QColor color, int thickness = 4);
    void onClickEditModeButton(const QString &caller);
    QString getEditModeArrowIcon(const QString &caller_id);

};

#endif // LENSEDITOR_H
