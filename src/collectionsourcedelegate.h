#ifndef COLLECTIONSOURCEDELEGATE_H
#define COLLECTIONSOURCEDELEGATE_H

#include <QStyledItemDelegate>

class CollectionSourceColorDelegate : public QStyledItemDelegate
{
public:
    explicit CollectionSourceColorDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

#endif // COLLECTIONSOURCEDELEGATE_H
