#ifndef COLLECTIONUTILS_H
#define COLLECTIONUTILS_H

#include "collectiontypes.h"

#include <QString>

namespace CollectionUtils {

QString extensionForKind(CollectionKind kind);
QString defaultColor(CollectionKind kind);
QString kindName(CollectionKind kind);
QString expandPath(const QString &path);
QString pathIdentity(const QString &path);
bool directoryLooksLikeVdir(const QString &path, CollectionKind kind);
QString normalizedHexColor(const QString &color);

} // namespace CollectionUtils

#endif // COLLECTIONUTILS_H
