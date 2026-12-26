#include "GraphicsView.h"

GraphicsView::GraphicsView(QWidget *parent)
    : QGraphicsView(parent)
    , currentMode(Pan)
    , isDrawing(false)
    , tempLine(nullptr)
    , tempPolygon(nullptr)
    , pixelsPerCm(0.0)
{
    setFocusPolicy(Qt::StrongFocus);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setRenderHint(QPainter::Antialiasing, true);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setRenderHint(QPainter::Antialiasing);

    // + нужен, чтобы mouseMoveEvent приходил без зажатой кнопки (кликовый режим)
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
}

void GraphicsView::setMode(Mode mode)
{
    currentMode = mode;
    isDrawing = false;
    isPanning = false;                                    // + сброс pan при смене режима

    if (mode == Pan) {
        setDragMode(QGraphicsView::ScrollHandDrag);
        setCursor(Qt::OpenHandCursor);
    } else {
        setDragMode(QGraphicsView::NoDrag);
        setCursor(Qt::CrossCursor);
    }
    if (tempLine) { delete tempLine; tempLine = nullptr; }
    if (tempPolygon) { delete tempPolygon; tempPolygon = nullptr; }
    polygonPoints.clear();
}

void GraphicsView::mousePressEvent(QMouseEvent *event)
{
    QPointF scenePos = mapToScene(event->pos());

    // средняя кнопка — pan в любом режиме
    if (event->button() == Qt::MiddleButton) {
        isPanning = true;
        panStartPos = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (currentMode == Pan && event->button() == Qt::LeftButton) {
        QGraphicsView::mousePressEvent(event);
        return;
    }

    if (currentMode == Calibration && event->button() == Qt::LeftButton) {
        if (!isDrawing) {
            startPoint = scenePos;
            isDrawing = true;

            QColor c(0, 50, 200, 178);
            tempLine = scene()->addLine(QLineF(startPoint, startPoint),
                                        QPen(c, 2));
        } else {
            isDrawing = false;
            if (tempLine) {
                scene()->removeItem(tempLine);
                delete tempLine;
                tempLine = nullptr;
            }

            bool ok;
            double realLength = QInputDialog::getDouble(this, "Калибровка",
                                                        "Введите реальную длину отрезка (в см):",
                                                        1.0, 0.0, 10000.0, 2, &ok);
            if (ok && realLength > 0) {
                emit calibrationCreated(startPoint, scenePos, realLength);
            }
        }
    }
    else if (currentMode == Line && event->button() == Qt::LeftButton) {
        if (!isDrawing) {
            startPoint = scenePos;
            isDrawing = true;

            QColor c(0, 200, 0, 178);
            tempLine = scene()->addLine(QLineF(startPoint, startPoint),
                                        QPen(c, 2));
        } else {
            isDrawing = false;
            if (tempLine) {
                scene()->removeItem(tempLine);
                delete tempLine;
                tempLine = nullptr;
            }

            emit lineCreated(startPoint, scenePos);
        }
    }
    else if (currentMode == Polygon && event->button() == Qt::LeftButton) {
        // + клик добавляет фиксированную вершину и обновляет предпросмотр
        polygonPoints.append(scenePos);
        updateTempPolygon(scenePos);
    }
}

void GraphicsView::mouseMoveEvent(QMouseEvent *event)
{
    if (isPanning) {
        QPoint delta = event->pos() - panStartPos;
        panStartPos = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept();
        return;
    }

    QPointF scenePos = mapToScene(event->pos());

    if (currentMode == Pan) {
        QGraphicsView::mouseMoveEvent(event);
        return;
    }

    if ((currentMode == Calibration || currentMode == Line) && isDrawing && tempLine) {
        tempLine->setLine(QLineF(startPoint, scenePos));
    }
    // + полигон: тянем последнее звено и замыкание за курсором
    if (currentMode == Polygon && !polygonPoints.isEmpty()) {
        updateTempPolygon(scenePos);
    }
}

void GraphicsView::mouseReleaseEvent(QMouseEvent *event)
{
    // завершение pan средней кнопкой
    if (event->button() == Qt::MiddleButton && isPanning) {
        isPanning = false;
        setCursor(currentMode == Pan ? Qt::OpenHandCursor : Qt::CrossCursor);
        event->accept();
        return;
    }

    // в режиме Pan — обычная обработка drag
    if (currentMode == Pan) {
        QGraphicsView::mouseReleaseEvent(event);
    }
    // Line / Calibration / Polygon завершаются кликом (см. mousePressEvent / keyPressEvent)
}

void GraphicsView::keyPressEvent(QKeyEvent *event)
{
    // + Esc отменяет текущую линию/калибровку
    if ((currentMode == Calibration || currentMode == Line) && isDrawing) {
        if (event->key() == Qt::Key_Escape) {
            if (tempLine) {
                scene()->removeItem(tempLine);
                delete tempLine;
                tempLine = nullptr;
            }
            isDrawing = false;
            event->accept();
            return;
        }
    }

    if (currentMode == Polygon) {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            finishPolygon();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Escape) {
            if (tempPolygon) {
                scene()->removeItem(tempPolygon);
                delete tempPolygon;
                tempPolygon = nullptr;
            }
            polygonPoints.clear();
            event->accept();
            return;
        }
    }
    QGraphicsView::keyPressEvent(event);
}

void GraphicsView::finishPolygon()
{
    if (tempPolygon) {
        scene()->removeItem(tempPolygon);
        delete tempPolygon;
        tempPolygon = nullptr;
    }

    if (polygonPoints.size() < 3) {
        polygonPoints.clear();
        return;
    }

    // пиксельная площадь (shoelace) — только для сигнала
    double areaPix = 0.0;
    int n = polygonPoints.size();
    for (int i = 0; i < n; ++i) {
        const QPointF &a = polygonPoints[i];
        const QPointF &b = polygonPoints[(i + 1) % n];
        areaPix += a.x() * b.y() - b.x() * a.y();
    }
    areaPix = std::abs(areaPix) / 2.0;

    emit measurementCreated("Polygon", areaPix, polygonPoints);

    polygonPoints.clear();
    isDrawing = false;
}

void GraphicsView::updateTempPolygon(const QPointF &cursor)
{
    if (polygonPoints.isEmpty()) return;

    QPainterPath path;
    path.moveTo(polygonPoints.first());
    for (int i = 1; i < polygonPoints.size(); ++i)
        path.lineTo(polygonPoints[i]);
    path.lineTo(cursor);
    path.closeSubpath();

    if (tempPolygon) {
        tempPolygon->setPath(path);
    } else {
        // + контур как у готового полигона (синий), 30% прозрачности;
        //   заливка ~10% — меньше, чем 20% у готового
        QPen pen(QColor(0, 100, 255, 178), 2);
        QBrush brush(QColor(0, 100, 255, 25));
        tempPolygon = scene()->addPath(path, pen, brush);
    }
}

void GraphicsView::clearAllMeasurements()
{
    for (QGraphicsItem *item : measurementItems) {
        scene()->removeItem(item);
        delete item;
    }
    measurementItems.clear();
}

void GraphicsView::undoLastMeasurement()
{
    if (!measurementItems.isEmpty()) {
        delete measurementItems.last();
        measurementItems.pop_back();
    }
}

void GraphicsView::wheelEvent(QWheelEvent *event)
{
    // Точка привязки под курсором
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);

    // Коэффициент масштабирования
    double scaleFactor = 1.15;

    if (event->angleDelta().y() > 0)
        scale(scaleFactor, scaleFactor);
    else
        scale(1.0 / scaleFactor, 1.0 / scaleFactor);

    event->accept();
}
