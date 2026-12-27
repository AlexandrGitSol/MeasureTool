#include "LineItem.h"
#include "LabelItem.h"
#include <QPen>
#include <QPainterPathStroker>
#include <QStyleOptionGraphicsItem>
#include <QStyle>
#include <cmath>

LineItem::LineItem(int index, QGraphicsItem *parent)
    : QGraphicsLineItem(parent)
    , m_index(index)
    , m_label(nullptr)
{
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setData(0, "line");

    QPen pen(QColor(0, 200, 0), 2);
    setPen(pen);

    m_label = new LabelItem(QString(), this);
    m_label->setColor(QColor(0, 200, 0));
    m_label->setZValue(1);
}

void LineItem::setIndex(int index)
{
    m_index = index;
    setData(1, index);
}

void LineItem::setLineData(const QPointF &p1, const QPointF &p2)
{
    m_p1 = p1;
    m_p2 = p2;
    setLine(QLineF(p1, p2));
    updateLabelPosition();
}

void LineItem::setLabelText(const QString &text)
{
    m_label->setText(text);
    updateLabelPosition();
}

void LineItem::updateLabelPosition()
{
    if (!m_label) return;
    QPointF center = (m_p1 + m_p2) / 2.0;
    QPointF dir = m_p2 - m_p1;
    QPointF pos;
    if (std::abs(dir.x()) > std::abs(dir.y()))
        pos = QPointF(center.x(), center.y() - 15);
    else
        pos = QPointF(center.x() + 15, center.y());
    QRectF br = m_label->boundingRect();
    m_label->setPos(pos.x() - br.width() / 2.0, pos.y() - br.height() / 2.0);
}

QPainterPath LineItem::shape() const
{
    QPainterPath path;
    path.moveTo(m_p1);
    path.lineTo(m_p2);
    QPainterPathStroker stroker;
    stroker.setWidth(10);
    return stroker.createStroke(path);
}

void LineItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    QStyleOptionGraphicsItem opt = *option;
    opt.state &= ~QStyle::State_Selected;
    QGraphicsLineItem::paint(painter, &opt, widget);
}

QVariant LineItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemSelectedHasChanged) {
        QColor color = value.toBool() ? QColor(255, 255, 255) : QColor(0, 200, 0);
        QPen pen = this->pen();
        pen.setColor(color);
        setPen(pen);
        if (m_label) m_label->setColor(color);
    }
    return QGraphicsLineItem::itemChange(change, value);
}
