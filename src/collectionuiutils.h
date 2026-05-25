#ifndef COLLECTIONUIUTILS_H
#define COLLECTIONUIUTILS_H

#include <QColor>
#include <QString>
#include <QVariant>

namespace CollectionUiUtils {

QColor validColor(const QString &color);
QColor colorOrDefault(const QString &color, const QColor &fallback);
QColor blended(const QColor &first, const QColor &second, qreal ratio);
QVariant colorDecoration(const QString &color);
QVariant colorSwatchDecoration(const QString &color);
QString tooltipLine(const QString &displayName);

} // namespace CollectionUiUtils

#endif // COLLECTIONUIUTILS_H
