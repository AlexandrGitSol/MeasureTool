#include "LabelItem.h"
#include <QFont>

LabelItem::LabelItem(const QString &text, QGraphicsItem *parent)
    : QGraphicsTextItem(text, parent)
{
    setAcceptedMouseButtons(Qt::NoButton);
    setFlag(QGraphicsItem::ItemIsSelectable, false);
    setFlag(QGraphicsItem::ItemIsMovable, false);
    QFont f = font();
    f.setPointSize(10);
    f.setBold(true);
    setFont(f);
}

void LabelItem::setColor(const QColor &color)
{
    setDefaultTextColor(color);
}

void LabelItem::setText(const QString &text)
{
    setPlainText(text);
}
