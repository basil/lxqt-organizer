#ifndef SIDEPANELDELEGATE_H
#define SIDEPANELDELEGATE_H

#include <QColor>
#include <QRect>
#include <QStyledItemDelegate>

namespace SidePanel {

enum Role
{
    TypeRole = Qt::UserRole + 1,
    KeyRole,
    CollectionIdRole,
    ColorRole,
};

enum class ItemType
{
    Source,
    Collection,
};

} // namespace SidePanel

class SidePanelDelegate final : public QStyledItemDelegate
{
public:
    explicit SidePanelDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    bool editorEvent(QEvent *event,
                     QAbstractItemModel *model,
                     const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

private:
    static SidePanel::ItemType itemType(const QModelIndex &index);
    static QRect sourceArrowRect(const QStyleOptionViewItem &option);
    static bool sourceExpanded(const QStyleOptionViewItem &option, const QModelIndex &index);
    static QRect collectionCheckRect(const QStyleOptionViewItem &option);
    static void drawColorCheckBox(QPainter *painter, const QRect &rect, const QColor &color, bool checked);
    static void
    drawElidedText(QPainter *painter, const QStyleOptionViewItem &option, const QRect &rect, const QString &text);
    static void toggleChecked(QAbstractItemModel *model, const QModelIndex &index);
};

#endif // SIDEPANELDELEGATE_H
