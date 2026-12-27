#ifndef LABELITEM_H
#define LABELITEM_H

#include <QGraphicsTextItem>

class LabelItem : public QGraphicsTextItem
{
public:
    explicit LabelItem(const QString &text, QGraphicsItem *parent = nullptr);

    void setColor(const QColor &color);
    void setText(const QString &text);
};

#endif // LABELITEM_H
