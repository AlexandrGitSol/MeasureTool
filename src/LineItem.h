#ifndef LINEITEM_H
#define LINEITEM_H

#include <QGraphicsLineItem>
#include <QPointF>

class LabelItem;

class LineItem : public QGraphicsLineItem
{
public:
    explicit LineItem(int index, QGraphicsItem *parent = nullptr);

    int index() const { return m_index; }
    void setIndex(int index);

    void setLineData(const QPointF &p1, const QPointF &p2);
    void setLabelText(const QString &text);
    void updateLabelPosition();

    QPainterPath shape() const override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    int m_index;
    LabelItem *m_label;
    QPointF m_p1, m_p2;
};

#endif // LINEITEM_H
