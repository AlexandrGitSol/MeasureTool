#ifndef CALIBRATIONITEM_H
#define CALIBRATIONITEM_H

#include <QGraphicsLineItem>
#include <QPointF>

class LabelItem;

class CalibrationItem : public QGraphicsLineItem
{
public:
    explicit CalibrationItem(QGraphicsItem *parent = nullptr);

    void setLineData(const QPointF &p1, const QPointF &p2);
    void setLabelText(const QString &text);
    void updateLabelPosition();

    QPainterPath shape() const override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    LabelItem *m_label;
    QPointF m_p1, m_p2;
};

#endif // CALIBRATIONITEM_H
