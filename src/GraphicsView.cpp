#include "GraphicsView.h"
#include "LineItem.h"
#include "PolygonItem.h"
#include "CalibrationItem.h"
#include <QPainterPath>
#include <QImage>
#include <QLineF>

static qreal sqDist(const QPointF& a, const QPointF& b) {
    const qreal dx = a.x() - b.x();
    const qreal dy = a.y() - b.y();
    return dx * dx + dy * dy;
}

GraphicsView::GraphicsView(QWidget *parent)
    : QGraphicsView(parent)
    , currentMode(Select)
    , isDrawing(false)
    , tempLine(nullptr)
    , tempPolygon(nullptr)
    , pixelsPerCm(0.0)
{
    setFocusPolicy(Qt::StrongFocus);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setRenderHint(QPainter::Antialiasing, true);
    setDragMode(QGraphicsView::RubberBandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
    setCursor(Qt::ArrowCursor);
}

void GraphicsView::setMode(Mode mode)
{
    if (dragOwner) {
        dragOwner = nullptr;
        dragPointIdx = -1;
        emit pointDragFinished();
    }
    currentMode = mode;
    isDrawing = false;
    isPanning = false;
    hoverOwner = nullptr;
    hoverPointIdx = -1;
    hideLens();

    if (mode == Select) {
        setDragMode(QGraphicsView::RubberBandDrag);
        setCursor(Qt::ArrowCursor);
    } else {
        setDragMode(QGraphicsView::NoDrag);
        setCursor(Qt::CrossCursor);
    }
    if (tempLine) { delete tempLine; tempLine = nullptr; }
    if (tempPolygon) { delete tempPolygon; tempPolygon = nullptr; }
    polygonPoints.clear();
    viewport()->update();
}

bool GraphicsView::findVertexAt(const QPointF& scenePos, VertexHit& out) const
{
    if (!scene()) return false;

    double zoom = transform().m11();
    if (zoom <= 0.0) zoom = 1.0;
    // 8 экранных пикселей в координатах сцены
    const qreal threshold = 8.0 / zoom;
    const qreal thresholdSq = threshold * threshold;

    for (QGraphicsItem* item : scene()->selectedItems()) {
        if (auto* li = dynamic_cast<LineItem*>(item)) {
            const QLineF l = li->line();
            if (sqDist(scenePos, l.p1()) < thresholdSq) { out = {item, 0, l.p1()}; return true; }
            if (sqDist(scenePos, l.p2()) < thresholdSq) { out = {item, 1, l.p2()}; return true; }
        } else if (auto* ci = dynamic_cast<CalibrationItem*>(item)) {
            const QLineF l = ci->line();
            if (sqDist(scenePos, l.p1()) < thresholdSq) { out = {item, 0, l.p1()}; return true; }
            if (sqDist(scenePos, l.p2()) < thresholdSq) { out = {item, 1, l.p2()}; return true; }
        } else if (auto* pi = dynamic_cast<PolygonItem*>(item)) {
            const QPolygonF poly = pi->polygon();
            for (int i = 0; i < poly.size(); ++i) {
                if (sqDist(scenePos, poly[i]) < thresholdSq) { out = {item, i, poly[i]}; return true; }
            }
        }
    }
    return false;
}

void GraphicsView::updateMagnifier(const QPointF& scenePos, const QPoint& viewportPos)
{
    const int lensSize = 100;
    const int screenGrab = 50;
    double zoom = transform().m11();
    if (zoom <= 0.0) zoom = 1.0;
    const double grabScene = screenGrab / zoom;

    const QRectF sourceRect(scenePos.x() - grabScene / 2.0,
                            scenePos.y() - grabScene / 2.0,
                            grabScene, grabScene);

    QImage img(lensSize, lensSize, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    scene()->render(&p, QRectF(0, 0, lensSize, lensSize), sourceRect);
    p.end();

    m_lensSource = QPixmap::fromImage(img);
    m_lensPos = viewportPos;
    m_lensVisible = true;
}

void GraphicsView::mousePressEvent(QMouseEvent *event)
{
    const QPointF scenePos = mapToScene(event->pos());

    if (event->button() == Qt::MiddleButton) {
        isPanning = true;
        panStartPos = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (currentMode == Select) {
        if (event->button() == Qt::LeftButton) {
            VertexHit hit;
            if (findVertexAt(scenePos, hit)) {
                dragOwner = hit.owner;
                dragPointIdx = hit.pointIdx;
                hoverOwner = nullptr;
                hoverPointIdx = -1;
                setCursor(Qt::ClosedHandCursor);
                emit pointDragStarted(dragOwner, dragPointIdx);
                viewport()->update();
                event->accept();
                return;
            }
        }
        QGraphicsView::mousePressEvent(event);
        return;
    }

    if (currentMode == Calibration && event->button() == Qt::LeftButton) {
        if (!isDrawing) {
            startPoint = scenePos;
            isDrawing = true;
            QColor c(0, 50, 200, 178);
            tempLine = scene()->addLine(QLineF(startPoint, startPoint), QPen(c, 2));
        } else {
            isDrawing = false;
            if (tempLine) {
                scene()->removeItem(tempLine);
                delete tempLine;
                tempLine = nullptr;
            }
            hideLens();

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
            tempLine = scene()->addLine(QLineF(startPoint, startPoint), QPen(c, 2));
        } else {
            isDrawing = false;
            if (tempLine) {
                scene()->removeItem(tempLine);
                delete tempLine;
                tempLine = nullptr;
            }
            hideLens();
            emit lineCreated(startPoint, scenePos);
        }
    }
    else if (currentMode == Polygon && event->button() == Qt::LeftButton) {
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

    const QPointF scenePos = mapToScene(event->pos());

    // Перетаскивание вершины
    if (dragOwner) {
        emit pointDragged(dragOwner, dragPointIdx, scenePos);
        updateMagnifier(scenePos, event->pos());
        viewport()->update();
        event->accept();
        return;
    }

    if (currentMode == Select) {
        if (event->buttons() == Qt::NoButton) {
            VertexHit hit;
            if (findVertexAt(scenePos, hit)) {
                if (hoverOwner != hit.owner || hoverPointIdx != hit.pointIdx) {
                    hoverOwner = hit.owner;
                    hoverPointIdx = hit.pointIdx;
                    viewport()->update();
                }
                setCursor(Qt::OpenHandCursor);
            } else {
                if (hoverOwner || hoverPointIdx >= 0) {
                    hoverOwner = nullptr;
                    hoverPointIdx = -1;
                    viewport()->update();
                }
                setCursor(Qt::ArrowCursor);
            }
        }
        QGraphicsView::mouseMoveEvent(event);
        return;
    }

    if ((currentMode == Calibration || currentMode == Line) && isDrawing && tempLine) {
        tempLine->setLine(QLineF(startPoint, scenePos));
    }
    if (currentMode == Polygon && !polygonPoints.isEmpty()) {
        updateTempPolygon(scenePos);
    }

    const bool needMagnifier =
        ((currentMode == Calibration || currentMode == Line) && isDrawing) ||
        (currentMode == Polygon && !polygonPoints.isEmpty());

    const bool wasVisible = m_lensVisible;

    if (needMagnifier) {
        updateMagnifier(scenePos, event->pos());
    } else {
        m_lensVisible = false;
    }

    if (m_lensVisible || wasVisible)
        viewport()->update();
}

void GraphicsView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton && isPanning) {
        isPanning = false;
        setCursor(currentMode == Select ? Qt::ArrowCursor : Qt::CrossCursor);
        event->accept();
        return;
    }

    if (dragOwner && event->button() == Qt::LeftButton) {
        dragOwner = nullptr;
        dragPointIdx = -1;
        setCursor(Qt::ArrowCursor);
        hideLens();
        emit pointDragFinished();
        viewport()->update();
        event->accept();
        return;
    }

    if (currentMode == Select) {
        QGraphicsView::mouseReleaseEvent(event);
    }
}

void GraphicsView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if ((currentMode == Calibration || currentMode == Line) && isDrawing) {
            if (tempLine) {
                scene()->removeItem(tempLine);
                delete tempLine;
                tempLine = nullptr;
            }
            isDrawing = false;
            hideLens();
            event->accept();
            return;
        }
        if (currentMode == Polygon && !polygonPoints.isEmpty()) {
            if (tempPolygon) {
                scene()->removeItem(tempPolygon);
                delete tempPolygon;
                tempPolygon = nullptr;
            }
            polygonPoints.clear();
            hideLens();
            event->accept();
            return;
        }
        if (currentMode != Select) {
            setMode(Select);
            event->accept();
            return;
        }
        if (scene()) {
            scene()->clearSelection();
        }
        event->accept();
        return;
    }

    if (currentMode == Polygon) {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            finishPolygon();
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
    hideLens();

    if (polygonPoints.size() < 3) {
        polygonPoints.clear();
        return;
    }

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
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    double scaleFactor = 1.15;
    if (event->angleDelta().y() > 0)
        scale(scaleFactor, scaleFactor);
    else
        scale(1.0 / scaleFactor, 1.0 / scaleFactor);
    event->accept();
}

void GraphicsView::hideLens()
{
    if (m_lensVisible) {
        m_lensVisible = false;
        viewport()->update();
    }
}

void GraphicsView::drawForeground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawForeground(painter, rect);

    // Хэндлы вершин для выделенных объектов (только в режиме Select)
    if (currentMode == Select && scene()) {
        painter->save();
        painter->resetTransform();
        painter->setRenderHint(QPainter::Antialiasing, true);

        for (QGraphicsItem* item : scene()->selectedItems()) {
            QColor color;
            QVector<QPointF> verts;

            if (auto* li = dynamic_cast<LineItem*>(item)) {
                color = QColor(0, 200, 0);
                const QLineF l = li->line();
                verts << l.p1() << l.p2();
            } else if (auto* ci = dynamic_cast<CalibrationItem*>(item)) {
                color = QColor(0, 50, 200);
                const QLineF l = ci->line();
                verts << l.p1() << l.p2();
            } else if (auto* pi = dynamic_cast<PolygonItem*>(item)) {
                color = QColor(255, 100, 0);
                const QPolygonF poly = pi->polygon();
                for (int i = 0; i < poly.size(); ++i) verts << poly[i];
            } else {
                continue;
            }

            for (int i = 0; i < verts.size(); ++i) {
                const QPointF vp = mapFromScene(verts[i]);
                const bool isDragged = (dragOwner == item && dragPointIdx == i);
                const bool isHovered = (hoverOwner == item && hoverPointIdx == i);

                const qreal size = isDragged ? 10.0 : (isHovered ? 9.0 : 7.0);
                const QRectF r(vp.x() - size / 2.0, vp.y() - size / 2.0, size, size);

                const QColor fill = isDragged ? QColor(Qt::white) : color;
                const QColor border = isDragged ? color : QColor(Qt::white);

                painter->setPen(QPen(border, isDragged ? 2.0 : 1.5));
                painter->setBrush(fill);
                painter->drawRect(r);
            }
        }

        painter->restore();
    }

    if (!m_lensVisible || m_lensSource.isNull()) return;

    painter->save();
    painter->resetTransform();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    const int size = 100;
    const int offset = 15;
    const QRect vp = viewport()->rect();

    qreal x = m_lensPos.x() + offset;
    qreal y = m_lensPos.y() - size - offset;

    if (x + size > vp.width())  x = m_lensPos.x() - size - offset;
    if (y < 0)                  y = m_lensPos.y() + offset;

    if (x + size > vp.width())  x = vp.width() - size;
    if (x < 0)                  x = 0;
    if (y + size > vp.height()) y = vp.height() - size;
    if (y < 0)                  y = 0;

    const QRectF target(x, y, size, size);
    QPainterPath path;
    path.addRoundedRect(target, 8, 8);

    painter->setClipPath(path);
    painter->fillRect(target, Qt::white);
    painter->drawPixmap(target, m_lensSource, m_lensSource.rect());

    painter->restore();
}
