#ifndef POLYGONITEM_H
#define POLYGONITEM_H

#include <QGraphicsPolygonItem>
#include <QPolygonF>

class LabelItem;

class PolygonItem : public QGraphicsPolygonItem
{
public:
    explicit PolygonItem(int index, QGraphicsItem *parent = nullptr);

    int index() const { return m_index; }
    void setIndex(int index);

    void setPolygonData(const QPolygonF &poly);
    void setLabelText(const QString &text);
    void updateLabelPosition();

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    int m_index;
    LabelItem *m_label;
};

#endif // POLYGONITEM_H
