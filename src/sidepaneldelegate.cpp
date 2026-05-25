#include "sidepaneldelegate.h"

#include <QApplication>
#include <QAbstractItemModel>
#include <QIcon>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QStyle>
#include <QTreeView>

SidePanelDelegate::SidePanelDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{}

void SidePanelDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    QStyleOptionViewItem panelOpt(opt);
    panelOpt.text.clear();
    panelOpt.icon = QIcon();
    panelOpt.features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration |
                           QStyleOptionViewItem::HasCheckIndicator);
    style->drawControl(QStyle::CE_ItemViewItem, &panelOpt, painter, opt.widget);

    const bool selected = opt.state & QStyle::State_Selected;
    const QColor textColor =
        selected ? opt.palette.color(QPalette::HighlightedText) : opt.palette.color(QPalette::Text);

    painter->save();
    painter->setPen(textColor);

    if (itemType(index) == SidePanel::ItemType::Source)
    {
        QFont font = opt.font;
        font.setBold(true);
        painter->setFont(font);

        const QRect arrowRect = sourceArrowRect(opt);
        const QRect textRect = opt.rect.adjusted(6, 0, -arrowRect.width() - 12, 0);
        drawElidedText(painter, opt, textRect, opt.text);

        QStyleOption arrowOpt;
        arrowOpt.rect = arrowRect;
        arrowOpt.palette = opt.palette;
        arrowOpt.state = QStyle::State_Enabled;
        if (selected)
        {
            arrowOpt.palette.setColor(QPalette::WindowText, textColor);
        }
        style->drawPrimitive(sourceExpanded(opt, index) ? QStyle::PE_IndicatorArrowDown
                                                        : QStyle::PE_IndicatorArrowRight,
                             &arrowOpt,
                             painter,
                             opt.widget);
    }
    else
    {
        const QRect checkRect = collectionCheckRect(opt);
        const QColor color = index.data(SidePanel::ColorRole).value<QColor>();
        const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
        drawColorCheckBox(
            painter, checkRect, color.isValid() ? color : opt.palette.color(QPalette::Highlight), checked);

        const QRect textRect = opt.rect.adjusted(checkRect.right() - opt.rect.left() + 8, 0, -6, 0);
        drawElidedText(painter, opt, textRect, opt.text);
    }

    painter->restore();
}

QSize SidePanelDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    QSize size = QStyledItemDelegate::sizeHint(option, index);
    size.setHeight(qMax(size.height(), 24));
    return size;
}

bool SidePanelDelegate::editorEvent(QEvent *event,
                                    QAbstractItemModel *model,
                                    const QStyleOptionViewItem &option,
                                    const QModelIndex &index)
{
    if (itemType(index) != SidePanel::ItemType::Collection)
    {
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    if (event->type() == QEvent::MouseButtonRelease)
    {
        QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() == Qt::LeftButton && collectionCheckRect(option).contains(mouseEvent->pos()))
        {
            toggleChecked(model, index);
            return true;
        }
    }
    else if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Space || keyEvent->key() == Qt::Key_Select)
        {
            toggleChecked(model, index);
            return true;
        }
    }

    return false;
}

SidePanel::ItemType SidePanelDelegate::itemType(const QModelIndex &index)
{
    return static_cast<SidePanel::ItemType>(index.data(SidePanel::TypeRole).toInt());
}

QRect SidePanelDelegate::sourceArrowRect(const QStyleOptionViewItem &option)
{
    QStyle *style = option.widget ? option.widget->style() : QApplication::style();
    const int width = style->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, option.widget);
    const int height = style->pixelMetric(QStyle::PM_IndicatorHeight, nullptr, option.widget);
    const QSize size(qMax(width, 12), qMax(height, 12));
    const QRect logicalRect(option.rect.right() - size.width() - 8,
                            option.rect.top() + (option.rect.height() - size.height()) / 2,
                            size.width(),
                            size.height());
    return QStyle::visualRect(option.direction, option.rect, logicalRect);
}

bool SidePanelDelegate::sourceExpanded(const QStyleOptionViewItem &option, const QModelIndex &index)
{
    const QTreeView *treeView = qobject_cast<const QTreeView *>(option.widget);
    return treeView && treeView->isExpanded(index);
}

QRect SidePanelDelegate::collectionCheckRect(const QStyleOptionViewItem &option)
{
    QStyle *style = option.widget ? option.widget->style() : QApplication::style();
    const int width = style->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, option.widget);
    const int height = style->pixelMetric(QStyle::PM_IndicatorHeight, nullptr, option.widget);
    const QSize size(qMax(width, 14), qMax(height, 14));
    const QRect logicalRect(option.rect.left() + 6,
                            option.rect.top() + (option.rect.height() - size.height()) / 2,
                            size.width(),
                            size.height());
    return QStyle::visualRect(option.direction, option.rect, logicalRect);
}

void SidePanelDelegate::drawColorCheckBox(QPainter *painter, const QRect &rect, const QColor &color, bool checked)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(QPen(color.darker(130)));
    painter->setBrush(checked ? color : Qt::NoBrush);
    painter->drawRect(rect.adjusted(1, 1, -1, -1));

    if (checked)
    {
        const QColor checkColor = color.lightness() < 128 ? QColor(Qt::white) : QColor(Qt::black);
        painter->setPen(QPen(checkColor, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawLine(QPoint(rect.left() + 4, rect.center().y()), QPoint(rect.left() + 6, rect.bottom() - 4));
        painter->drawLine(QPoint(rect.left() + 6, rect.bottom() - 4), QPoint(rect.right() - 3, rect.top() + 4));
    }
    painter->restore();
}

void SidePanelDelegate::drawElidedText(QPainter *painter,
                                       const QStyleOptionViewItem &option,
                                       const QRect &rect,
                                       const QString &text)
{
    painter->drawText(rect,
                      Qt::AlignVCenter | Qt::AlignLeft,
                      option.fontMetrics.elidedText(text, option.textElideMode, rect.width()));
}

void SidePanelDelegate::toggleChecked(QAbstractItemModel *model, const QModelIndex &index)
{
    const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
    model->setData(index, checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
}
