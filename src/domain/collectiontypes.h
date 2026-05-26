#ifndef COLLECTIONTYPES_H
#define COLLECTIONTYPES_H

#include <QString>

enum class CollectionKind
{
    Calendar,
    AddressBook,
};

enum class CollectionSourceType
{
    Vdir,
    Discover,
};

enum class CollectionAccess
{
    ReadWrite,
    ReadOnly,
    Invalid,
};

// Collection and CollectionSource intentionally live in domain as application
// value types. Services own discovery, persistence, and policy; domain owns the
// stable identifiers, paths, access flags, and display fields shared across
// services, storage adapters, and UI models.
struct CollectionSource
{
    QString id;
    CollectionKind kind = CollectionKind::Calendar;
    CollectionSourceType type = CollectionSourceType::Vdir;
    QString path;
    QString runtimePath;
    QString displayName;
    QString color;
    bool readOnly = false;
    bool valid = true;
    bool writeMetadata = false;
    QString status;
};

struct Collection
{
    QString id;
    QString sourceId;
    CollectionKind kind = CollectionKind::Calendar;
    QString path;
    QString canonicalPath;
    QString displayName;
    QString color;
    CollectionAccess access = CollectionAccess::Invalid;
    bool discovered = false;
    bool hasOrder = false;
    int order = 0;
    QString status;

    bool isValid() const { return access != CollectionAccess::Invalid; }
    bool isWritable() const { return access == CollectionAccess::ReadWrite; }
    bool isReadOnly() const { return access == CollectionAccess::ReadOnly; }

    bool operator==(const Collection &) const = default;
};

#endif // COLLECTIONTYPES_H
