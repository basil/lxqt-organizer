#include "collectionsourcedelegate.h"

#include "collectionsourcemodel.h"

#include <QApplication>
#include <QColor>
#include <QPainter>
#include <QStyle>

CollectionSourceColorDelegate::CollectionSourceColorDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{}

void CollectionSourceColorDelegate::paint(QPainter *painter,
                                          const QStyleOptionViewItem &option,
                                          const QModelIndex &index) const
{
    QStyleOptionViewItem itemOption(option);
    initStyleOption(&itemOption, index);
    itemOption.text.clear();

    QStyle *style = itemOption.widget ? itemOption.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &itemOption, painter, itemOption.widget);

    const QColor color = index.data(CollectionSourceModel::ColorRole).value<QColor>();
    if (!color.isValid())
    {
        style->drawItemText(painter,
                            itemOption.rect,
                            Qt::AlignCenter,
                            itemOption.palette,
                            itemOption.state & QStyle::State_Enabled,
                            index.data(Qt::DisplayRole).toString());
        return;
    }

    const int side = qMin(itemOption.rect.width(), itemOption.rect.height()) - 8;
    if (side <= 0)
    {
        return;
    }
    const QRect swatch(QPoint(itemOption.rect.center().x() - side / 2, itemOption.rect.center().y() - side / 2),
                       QSize(side, side));

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(itemOption.palette.mid().color());
    painter->setBrush(color);
    painter->drawRect(swatch.adjusted(0, 0, -1, -1));
    painter->restore();
}
