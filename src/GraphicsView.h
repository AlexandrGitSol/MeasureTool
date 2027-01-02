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

class QGraphicsItem;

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

    void pointDragStarted(QGraphicsItem* owner, int pointIdx);
    void pointDragged(QGraphicsItem* owner, int pointIdx, const QPointF& newPos);
    void pointDragFinished();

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
    void updateMagnifier(const QPointF& scenePos, const QPoint& viewportPos);

    struct VertexHit {
        QGraphicsItem* owner = nullptr;
        int pointIdx = -1;
        QPointF pos;
    };
    bool findVertexAt(const QPointF& scenePos, VertexHit& out) const;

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

    // Перетаскивание вершин
    QGraphicsItem* dragOwner = nullptr;
    int dragPointIdx = -1;
    QGraphicsItem* hoverOwner = nullptr;
    int hoverPointIdx = -1;
};

#endif // GRAPHICSVIEW_H
