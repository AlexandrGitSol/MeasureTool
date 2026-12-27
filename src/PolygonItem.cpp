#include "PolygonItem.h"
#include "LabelItem.h"
#include <QPen>
#include <QBrush>
#include <QStyleOptionGraphicsItem>
#include <QStyle>

PolygonItem::PolygonItem(int index, QGraphicsItem *parent)
    : QGraphicsPolygonItem(parent)
    , m_index(index)
    , m_label(nullptr)
{
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setData(0, "polygon");

    QPen pen(QColor(255, 100, 0), 2);
    QBrush brush(QColor(255, 240, 200, 51));
    setPen(pen);
    setBrush(brush);

    m_label = new LabelItem(QString(), this);
    m_label->setColor(QColor(150, 50, 0));
    m_label->setZValue(1);
}

void PolygonItem::setIndex(int index)
{
    m_index = index;
    setData(1, index);
}

void PolygonItem::setPolygonData(const QPolygonF &poly)
{
    setPolygon(poly);
    updateLabelPosition();
}

void PolygonItem::setLabelText(const QString &text)
{
    m_label->setText(text);
    updateLabelPosition();
}

void PolygonItem::updateLabelPosition()
{
    if (!m_label) return;
    QPolygonF poly = polygon();
    if (poly.isEmpty()) return;
    QPointF center(0, 0);
    for (const auto &p : poly) center += p;
    center /= poly.size();
    QRectF br = m_label->boundingRect();
    m_label->setPos(center.x() - br.width() / 2.0, center.y() - br.height() / 2.0);
}

void PolygonItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    QStyleOptionGraphicsItem opt = *option;
    opt.state &= ~QStyle::State_Selected;
    QGraphicsPolygonItem::paint(painter, &opt, widget);
}

QVariant PolygonItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemSelectedHasChanged) {
        bool sel = value.toBool();
        QPen pen = this->pen();
        pen.setColor(sel ? QColor(255, 255, 255) : QColor(255, 100, 0));
        setPen(pen);
        QBrush brush = this->brush();
        brush.setColor(sel ? QColor(255, 255, 255, 51) : QColor(255, 240, 200, 51));
        setBrush(brush);
        if (m_label) m_label->setColor(sel ? QColor(255, 255, 255) : QColor(150, 50, 0));
    }
    return QGraphicsPolygonItem::itemChange(change, value);
}
