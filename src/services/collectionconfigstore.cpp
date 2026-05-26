#include "collectionconfigstore.h"

#include "collectionutils.h"
#include "vdir.h"
#include "vdirioscheduler.h"

#include <LXQt/Settings>
#include <XdgDirs>

#include <QDir>
#include <QFileInfo>
#include <QMetaType>
#include <QSet>
#include <QSettings>
#include <QStringList>
#include <QVariant>

namespace {

using CollectionUtils::defaultColor;
using CollectionUtils::expandPath;
using CollectionUtils::extensionForKind;
using CollectionUtils::kindName;
using CollectionUtils::normalizedHexColor;
using CollectionUtils::pathIdentity;

QString organizerDataPath(const QString &subPath)
{
    const QString dataHome = XdgDirs::dataHome();
    return dataHome.isEmpty() ? QString() : QDir(dataHome).filePath(QStringLiteral("lxqt-organizer/") + subPath);
}

QString sourceGroup(CollectionKind kind)
{
    return kind == CollectionKind::Calendar ? QStringLiteral("Calendars") : QStringLiteral("AddressBooks");
}

QString sourceTitle(const CollectionSource &source)
{
    return source.displayName.isEmpty() ? source.id : source.displayName;
}

bool validSourceId(const QString &id)
{
    if (id.isEmpty() || id.startsWith(QLatin1Char('.')) || id.endsWith(QLatin1Char('.')))
    {
        return false;
    }
    for (const QChar ch : id)
    {
        if ((ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) || (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z')) ||
            (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) || ch == QLatin1Char('_') || ch == QLatin1Char('-') ||
            ch == QLatin1Char('.'))
        {
            continue;
        }
        return false;
    }
    return true;
}

QStringList stringListValue(const QVariant &value)
{
    if (value.metaType().id() == QMetaType::QStringList)
    {
        return value.toStringList();
    }
    const QString string = value.toString();
    return string.isEmpty() ? QStringList() : string.split(QLatin1Char(','), Qt::SkipEmptyParts);
}

void appendStatus(QStringList *status, const QString &message)
{
    if (status && !message.isEmpty())
    {
        status->append(message);
    }
}

StorageStatus writeSourceMetadata(const CollectionSource &source, const VdirIoScheduler &vdirIo)
{
    if (source.type != CollectionSourceType::Vdir || source.readOnly)
    {
        return StorageStatus::Ok;
    }

    const QString path = expandPath(source.path);
    if (!QFileInfo(path).isDir())
    {
        return StorageStatus::Ok;
    }

    return vdirIo.runSync(VdirPath::fromCanonicalPath(path),
                          QStringLiteral("source metadata write"),
                          StorageStatus::IoError,
                          [source, path] {
                              const Vdir vdir(path, extensionForKind(source.kind));
                              if (!source.displayName.trimmed().isEmpty())
                              {
                                  const StorageStatus status =
                                      vdir.writeMetadata(QStringLiteral("displayname"), source.displayName.trimmed());
                                  if (status != StorageStatus::Ok)
                                  {
                                      return status;
                                  }
                              }
                              const QString color = normalizedHexColor(source.color);
                              if (!color.isEmpty())
                              {
                                  const StorageStatus status = vdir.writeMetadata(QStringLiteral("color"), color);
                                  if (status != StorageStatus::Ok)
                                  {
                                      return status;
                                  }
                              }
                              return StorageStatus::Ok;
                          });
}

StorageStatus initializeCollectionMetadata(const Vdir &vdir, const QString &displayName, const QString &color)
{
    const QString displayNameFile = QDir(vdir.path()).filePath(QStringLiteral("displayname"));
    if (!QFileInfo::exists(displayNameFile) && !displayName.trimmed().isEmpty())
    {
        const StorageStatus status = vdir.writeMetadata(QStringLiteral("displayname"), displayName.trimmed());
        if (status != StorageStatus::Ok)
        {
            return status;
        }
    }

    const QString normalizedColor = normalizedHexColor(color);
    const QString colorFile = QDir(vdir.path()).filePath(QStringLiteral("color"));
    if (!normalizedColor.isEmpty() && !QFileInfo::exists(colorFile))
    {
        const StorageStatus status = vdir.writeMetadata(QStringLiteral("color"), normalizedColor);
        if (status != StorageStatus::Ok)
        {
            return status;
        }
    }
    return StorageStatus::Ok;
}

} // namespace

bool CollectionConfigStore::load(LoadedConfig *config) const
{
    if (!config)
    {
        return false;
    }

    *config = LoadedConfig();

    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    if (!settings.childGroups().contains(QStringLiteral("Collections")))
    {
        if (setupFirstLaunch(&config->status) != StorageStatus::Ok)
        {
            return false;
        }
    }

    return loadSettings(config);
}

CollectionSaveResult CollectionConfigStore::saveConfiguredSources(const VdirIoScheduler &vdirIo,
                                                                  const QList<CollectionSource> &calendarSources,
                                                                  const QList<CollectionSource> &addressBookSources,
                                                                  const QString &defaultCalendarId,
                                                                  const QString &defaultCalendarPath,
                                                                  const QString &defaultAddressBookId,
                                                                  const QString &defaultAddressBookPath)
{
    CollectionSaveResult result;

    auto idsFor = [](const QList<CollectionSource> &sources) {
        QStringList ids;
        for (const CollectionSource &source : sources)
        {
            ids.append(source.id);
        }
        return ids;
    };

    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    settings.beginGroup(QStringLiteral("Collections"));
    settings.setValue(QStringLiteral("CalendarIds"), idsFor(calendarSources));
    settings.setValue(QStringLiteral("AddressBookIds"), idsFor(addressBookSources));
    settings.setValue(QStringLiteral("DefaultCalendar"), defaultCalendarId);
    settings.setValue(QStringLiteral("DefaultCalendarPath"), defaultCalendarPath);
    settings.setValue(QStringLiteral("DefaultAddressBook"), defaultAddressBookId);
    settings.setValue(QStringLiteral("DefaultAddressBookPath"), defaultAddressBookPath);

    auto saveKind = [&settings, idsFor, &result, &vdirIo](CollectionKind kind, const QList<CollectionSource> &sources) {
        const QString groupName = sourceGroup(kind);
        const QStringList ids = idsFor(sources);

        settings.beginGroup(groupName);
        const QStringList oldGroups = settings.childGroups();
        for (const QString &oldGroup : oldGroups)
        {
            if (!ids.contains(oldGroup))
            {
                settings.remove(oldGroup);
            }
        }

        for (const CollectionSource &source : sources)
        {
            settings.beginGroup(source.id);
            settings.setValue(QStringLiteral("Type"),
                              source.type == CollectionSourceType::Vdir ? QStringLiteral("vdir")
                                                                        : QStringLiteral("discover"));
            settings.setValue(QStringLiteral("Path"), source.path);
            settings.setValue(QStringLiteral("DisplayName"), source.displayName);
            settings.setValue(QStringLiteral("Color"), source.color);
            settings.setValue(QStringLiteral("ReadOnly"), source.readOnly);
            settings.endGroup();
            const StorageStatus metadataStatus =
                source.writeMetadata ? writeSourceMetadata(source, vdirIo) : StorageStatus::Ok;
            if (metadataStatus != StorageStatus::Ok)
            {
                result.warnings.append(QStringLiteral("Could not write vdir metadata for %1 source '%2': %3.")
                                           .arg(kindName(kind),
                                                sourceTitle(source),
                                                QString::fromLatin1(storageStatusName(metadataStatus))));
            }
        }
        settings.endGroup();
    };

    saveKind(CollectionKind::Calendar, calendarSources);
    saveKind(CollectionKind::AddressBook, addressBookSources);
    settings.endGroup();
    settings.sync();
    result.status = settings.status() == QSettings::NoError ? StorageStatus::Ok : StorageStatus::IoError;
    return result;
}

StorageStatus CollectionConfigStore::setupFirstLaunch(QStringList *status) const
{
    const QString calendarSourcePath = organizerDataPath(QStringLiteral("calendars"));
    const QString addressBookSourcePath = organizerDataPath(QStringLiteral("contacts"));
    const QString calendarPath = QDir(calendarSourcePath).filePath(QStringLiteral("personal"));
    const QString addressBookPath = QDir(addressBookSourcePath).filePath(QStringLiteral("personal"));
    if (calendarSourcePath.isEmpty() || addressBookSourcePath.isEmpty())
    {
        appendStatus(status, QStringLiteral("Could not determine XDG data home for first-launch collections."));
        return StorageStatus::IoError;
    }

    Vdir calendar(calendarPath, QStringLiteral("ics"));
    Vdir addressBook(addressBookPath, QStringLiteral("vcf"));
    const StorageStatus calendarStatus = calendar.ensure();
    const StorageStatus addressBookStatus = addressBook.ensure();
    if (calendarStatus != StorageStatus::Ok || addressBookStatus != StorageStatus::Ok)
    {
        appendStatus(status, QStringLiteral("Could not create first-launch vdir collections."));
        return calendarStatus != StorageStatus::Ok ? calendarStatus : addressBookStatus;
    }
    const StorageStatus calendarMetadataStatus =
        initializeCollectionMetadata(calendar, QStringLiteral("Personal"), defaultColor(CollectionKind::Calendar));
    const StorageStatus addressBookMetadataStatus = initializeCollectionMetadata(
        addressBook, QStringLiteral("Personal"), defaultColor(CollectionKind::AddressBook));
    if (calendarMetadataStatus != StorageStatus::Ok || addressBookMetadataStatus != StorageStatus::Ok)
    {
        appendStatus(status, QStringLiteral("Could not initialize first-launch vdir collection metadata."));
        return calendarMetadataStatus != StorageStatus::Ok ? calendarMetadataStatus : addressBookMetadataStatus;
    }

    const QString calendarDefaultPath = pathIdentity(calendarPath);
    const QString addressBookDefaultPath = pathIdentity(addressBookPath);
    if (calendarDefaultPath.isEmpty() || addressBookDefaultPath.isEmpty())
    {
        appendStatus(status, QStringLiteral("Could not resolve first-launch vdir collections."));
        return StorageStatus::IoError;
    }

    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    settings.beginGroup(QStringLiteral("Collections"));
    settings.setValue(QStringLiteral("CalendarIds"), QStringList{QStringLiteral("local")});
    settings.setValue(QStringLiteral("AddressBookIds"), QStringList{QStringLiteral("local")});
    settings.setValue(QStringLiteral("DefaultCalendar"), QStringLiteral("local"));
    settings.setValue(QStringLiteral("DefaultCalendarPath"), calendarDefaultPath);
    settings.setValue(QStringLiteral("DefaultAddressBook"), QStringLiteral("local"));
    settings.setValue(QStringLiteral("DefaultAddressBookPath"), addressBookDefaultPath);

    settings.beginGroup(QStringLiteral("Calendars"));
    settings.beginGroup(QStringLiteral("local"));
    settings.setValue(QStringLiteral("Type"), QStringLiteral("discover"));
    settings.setValue(QStringLiteral("Path"), calendarSourcePath);
    settings.setValue(QStringLiteral("DisplayName"), QStringLiteral("Local Calendars"));
    settings.setValue(QStringLiteral("Color"), defaultColor(CollectionKind::Calendar));
    settings.setValue(QStringLiteral("ReadOnly"), false);
    settings.endGroup();
    settings.endGroup();

    settings.beginGroup(QStringLiteral("AddressBooks"));
    settings.beginGroup(QStringLiteral("local"));
    settings.setValue(QStringLiteral("Type"), QStringLiteral("discover"));
    settings.setValue(QStringLiteral("Path"), addressBookSourcePath);
    settings.setValue(QStringLiteral("DisplayName"), QStringLiteral("Local Contacts"));
    settings.setValue(QStringLiteral("Color"), defaultColor(CollectionKind::AddressBook));
    settings.setValue(QStringLiteral("ReadOnly"), false);
    settings.endGroup();
    settings.endGroup();

    settings.endGroup();
    settings.sync();
    return settings.status() == QSettings::NoError ? StorageStatus::Ok : StorageStatus::IoError;
}

bool CollectionConfigStore::loadSettings(LoadedConfig *config) const
{
    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    settings.beginGroup(QStringLiteral("Collections"));

    if (!settings.contains(QStringLiteral("CalendarIds")))
    {
        appendStatus(&config->status, QStringLiteral("Collection settings are missing CalendarIds."));
    }
    if (!settings.contains(QStringLiteral("AddressBookIds")))
    {
        appendStatus(&config->status, QStringLiteral("Collection settings are missing AddressBookIds."));
    }
    const QStringList calendarIds = stringListValue(settings.value(QStringLiteral("CalendarIds")));
    const QStringList addressBookIds = stringListValue(settings.value(QStringLiteral("AddressBookIds")));
    config->defaultCalendarId = settings.value(QStringLiteral("DefaultCalendar")).toString();
    const QString configuredDefaultCalendarPath = settings.value(QStringLiteral("DefaultCalendarPath")).toString();
    config->defaultCalendarPath =
        configuredDefaultCalendarPath.isEmpty() ? QString() : pathIdentity(expandPath(configuredDefaultCalendarPath));
    config->defaultAddressBookId = settings.value(QStringLiteral("DefaultAddressBook")).toString();
    const QString configuredDefaultAddressBookPath =
        settings.value(QStringLiteral("DefaultAddressBookPath")).toString();
    config->defaultAddressBookPath = configuredDefaultAddressBookPath.isEmpty()
                                         ? QString()
                                         : pathIdentity(expandPath(configuredDefaultAddressBookPath));

    auto appendSource = [config](const CollectionSource &source) {
        if (source.kind == CollectionKind::Calendar)
        {
            config->calendarSources.append(source);
        }
        else
        {
            config->addressBookSources.append(source);
        }
    };

    auto loadKind = [&](CollectionKind kind, const QStringList &ids) {
        QSet<QString> seenIds;
        QSet<QString> seenPaths;
        settings.beginGroup(sourceGroup(kind));
        const QStringList childGroups = settings.childGroups();
        for (const QString &id : ids)
        {
            const QString foldedId = id.toCaseFolded();
            if (seenIds.contains(foldedId))
            {
                CollectionSource duplicateSource;
                duplicateSource.id = id;
                duplicateSource.kind = kind;
                duplicateSource.valid = false;
                duplicateSource.status = QStringLiteral("Duplicate internal identifier.");
                appendSource(duplicateSource);
                continue;
            }
            seenIds.insert(foldedId);

            CollectionSource source;
            source.id = id;
            source.kind = kind;
            if (!validSourceId(id))
            {
                source.valid = false;
                source.status = QStringLiteral("Invalid internal identifier.");
            }
            if (!childGroups.contains(id))
            {
                source.valid = false;
                source.status = QStringLiteral("Listed source group is missing.");
                appendSource(source);
                continue;
            }

            settings.beginGroup(id);
            const QString type = settings.value(QStringLiteral("Type"), QStringLiteral("vdir")).toString().toLower();
            if (type == QLatin1String("vdir"))
            {
                source.type = CollectionSourceType::Vdir;
            }
            else if (type == QLatin1String("discover"))
            {
                source.type = CollectionSourceType::Discover;
            }
            else
            {
                source.valid = false;
                source.status = QStringLiteral("Unknown source type.");
            }
            source.path = settings.value(QStringLiteral("Path")).toString();
            source.runtimePath = expandPath(source.path);
            source.displayName = settings.value(QStringLiteral("DisplayName")).toString().trimmed();
            const QString rawColor = settings.value(QStringLiteral("Color")).toString().trimmed();
            source.color = rawColor;
            if (!rawColor.isEmpty() && normalizedHexColor(rawColor).isEmpty())
            {
                source.status = QStringLiteral("Invalid configured color ignored.");
            }
            source.readOnly = settings.value(QStringLiteral("ReadOnly"), false).toBool();
            settings.endGroup();

            if (source.path.trimmed().isEmpty())
            {
                source.valid = false;
                source.status = QStringLiteral("Source path is empty.");
            }
            if (source.type == CollectionSourceType::Vdir && source.valid)
            {
                const QString identity = pathIdentity(source.runtimePath);
                if (identity.isEmpty())
                {
                    source.valid = false;
                    source.status = QStringLiteral("Explicit vdir path does not exist.");
                }
                else if (seenPaths.contains(identity))
                {
                    source.valid = false;
                    source.status = QStringLiteral("Duplicate explicit vdir path.");
                }
                else
                {
                    seenPaths.insert(identity);
                }
            }

            appendSource(source);
        }
        settings.endGroup();
    };

    loadKind(CollectionKind::Calendar, calendarIds);
    loadKind(CollectionKind::AddressBook, addressBookIds);

    settings.endGroup();
    return true;
}
