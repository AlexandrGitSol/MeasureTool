#ifndef GRAPHICSVIEW_H
#define GRAPHICSVIEW_H

#include <QGraphicsView>
#include <QVector>
#include <QPointF>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QGraphicsLineItem>
#include <QGraphicsPathItem>
#include <QPen>
#include <QInputDialog>
#include <QScrollBar>
#include <QPixmap>
#include <QPainter>

class GraphicsView : public QGraphicsView
{
    Q_OBJECT

public:
    enum Mode { Select, Calibration, Line, Polygon };
    explicit GraphicsView(QWidget *parent = nullptr);
    void setMode(Mode mode);
    void clearAllMeasurements();
    void undoLastMeasurement();

signals:
    void calibrationDone(double pixelsPerCm);
    void measurementCreated(const QString& type, double value, const QVector<QPointF>& points);
    void lineMeasured(double lengthCm);
    void calibrationCreated(const QPointF& p1, const QPointF& p2, double realLength);
    void lineCreated(const QPointF& p1, const QPointF& p2);

protected:
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
    void finishPolygon();
    void updateTempPolygon(const QPointF &cursor);
    void hideLens();

    Mode currentMode;
    bool isDrawing;
    QPointF startPoint;
    QVector<QPointF> polygonPoints;
    QGraphicsLineItem *tempLine;
    QGraphicsPathItem *tempPolygon;
    QVector<QGraphicsItem*> measurementItems;
    double pixelsPerCm;

    bool isPanning = false;
    QPoint panStartPos;

    QPixmap m_lensSource;
    QPoint m_lensPos;
    bool m_lensVisible = false;
};

#endif // GRAPHICSVIEW_H
