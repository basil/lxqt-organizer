#include "collectionuiutils.h"

#include <QCoreApplication>
#include <QIcon>
#include <QPainter>
#include <QPen>
#include <QPixmap>

namespace CollectionUiUtils {

QColor validColor(const QString &color)
{
    const QColor parsed(color);
    return parsed.isValid() ? parsed : QColor();
}

QColor colorOrDefault(const QString &color, const QColor &fallback)
{
    const QColor parsed = validColor(color);
    return parsed.isValid() ? parsed : fallback;
}

QColor blended(const QColor &first, const QColor &second, qreal ratio)
{
    const qreal inverse = 1.0 - ratio;
    return QColor(qRound(first.red() * inverse + second.red() * ratio),
                  qRound(first.green() * inverse + second.green() * ratio),
                  qRound(first.blue() * inverse + second.blue() * ratio));
}

QVariant colorDecoration(const QString &color)
{
    const QColor parsed = validColor(color);
    return parsed.isValid() ? QVariant(parsed) : QVariant();
}

QVariant colorSwatchDecoration(const QString &color)
{
    const QColor parsed = validColor(color);
    if (!parsed.isValid())
    {
        return {};
    }

    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(parsed.darker(130)));
    painter.setBrush(parsed);
    painter.drawRoundedRect(QRectF(3, 3, 10, 10), 2, 2);
    return QIcon(pixmap);
}

QString tooltipLine(const QString &displayName)
{
    return displayName.isEmpty() ? QString()
                                 : QCoreApplication::translate("CollectionUiUtils", "Collection: %1").arg(displayName);
}

} // namespace CollectionUiUtils
