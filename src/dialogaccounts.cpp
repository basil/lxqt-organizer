#include "dialogaccounts.h"
#include "ui_dialogaccounts.h"

#include "collectionconfigstore.h"
#include "collectioncatalog.h"
#include "collectionsourcepage.h"
#include "collectionutils.h"
#include "dialogaccountsource.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QStorageInfo>
#include <QTabWidget>

namespace {

QString comboKey(const QString &sourceId, const QString &path)
{
    return sourceId + QLatin1Char('\n') + path;
}

QString keyId(const QString &key)
{
    return key.section(QLatin1Char('\n'), 0, 0);
}

QString keyPath(const QString &key)
{
    return key.section(QLatin1Char('\n'), 1);
}

using CollectionUtils::expandPath;
using CollectionUtils::pathIdentity;

bool hasWildcard(const QString &path)
{
    return path.contains(QRegularExpression(QStringLiteral("[*?]")));
}

QString displayPathForSource(const CollectionSource &source)
{
    return source.path;
}

bool discoverPathContainsPath(const QString &path, const QString &canonicalPath)
{
    const QDir root(expandPath(path));
    if (!root.exists())
    {
        return false;
    }

    const QFileInfoList children = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name);
    for (const QFileInfo &child : children)
    {
        if (pathIdentity(child.absoluteFilePath()) == canonicalPath)
        {
            return true;
        }
    }
    return false;
}

bool defaultKeyIsWritableCollection(const QList<Collection> &collections,
                                    const QList<CollectionSource> &sources,
                                    const QString &key)
{
    const QString id = keyId(key);
    const QString path = keyPath(key);
    if (id.isEmpty())
    {
        return true;
    }
    const CollectionSource *matchingSource = nullptr;
    for (const CollectionSource &source : sources)
    {
        if (source.id == id)
        {
            matchingSource = &source;
            break;
        }
    }
    if (!matchingSource || matchingSource->readOnly)
    {
        return false;
    }
    if (path.isEmpty())
    {
        if (matchingSource->type == CollectionSourceType::Vdir)
        {
            const QString expanded = expandPath(matchingSource->path);
            return QFileInfo(expanded).isDir() && QFileInfo(expanded).isWritable() &&
                   QStorageInfo(expanded).isReady() && !QStorageInfo(expanded).isReadOnly();
        }
        return false;
    }
    if (matchingSource->type != CollectionSourceType::Discover || !discoverPathContainsPath(matchingSource->path, path))
    {
        return false;
    }
    for (const Collection &collection : collections)
    {
        if (collection.sourceId == id && collection.canonicalPath == path)
        {
            return collection.isWritable();
        }
    }
    return false;
}

bool discoverPathLooksLarge(const QString &path, int limit)
{
    const QDir root(expandPath(path));
    if (!root.exists())
    {
        return false;
    }

    return root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name).size() > limit;
}

QString safeSourceIdBase(const QString &displayName)
{
    QString id;
    bool previousSeparator = false;
    for (const QChar ch : displayName.trimmed())
    {
        if ((ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) || (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z')) ||
            (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')))
        {
            id.append(ch.toLower());
            previousSeparator = false;
        }
        else if (ch == QLatin1Char('_') || ch == QLatin1Char('-') || ch.isSpace())
        {
            if (!previousSeparator && !id.isEmpty())
            {
                id.append(QLatin1Char('-'));
                previousSeparator = true;
            }
        }
        else if (ch == QLatin1Char('.') && !id.isEmpty() && !previousSeparator)
        {
            id.append(ch);
            previousSeparator = true;
        }
    }

    while (id.endsWith(QLatin1Char('.')) || id.endsWith(QLatin1Char('-')))
    {
        id.chop(1);
    }
    return id.isEmpty() ? QStringLiteral("source") : id;
}

QString suggestedSourceId(const QString &displayName, const QList<CollectionSource> &sources)
{
    const QString base = safeSourceIdBase(displayName);
    QSet<QString> used;
    for (const CollectionSource &source : sources)
    {
        used.insert(source.id.toCaseFolded());
    }

    QString candidate = base;
    int suffix = 2;
    while (used.contains(candidate.toCaseFolded()))
    {
        candidate = QStringLiteral("%1-%2").arg(base).arg(suffix);
        ++suffix;
    }
    return candidate;
}

const CollectionSource *editedSourceForCollection(const Collection &collection, const QList<CollectionSource> &sources)
{
    for (const CollectionSource &source : sources)
    {
        if (!source.valid || source.id != collection.sourceId ||
            source.type != (collection.discovered ? CollectionSourceType::Discover : CollectionSourceType::Vdir))
        {
            continue;
        }
        if (source.type == CollectionSourceType::Discover)
        {
            if (discoverPathContainsPath(source.path, collection.canonicalPath))
            {
                return &source;
            }
        }
        else if (pathIdentity(expandPath(source.path)) == collection.canonicalPath)
        {
            return &source;
        }
    }
    return nullptr;
}

QList<CollectionSourcePage::DefaultItem> defaultItemsForSources(const QList<Collection> &collections,
                                                                const QList<CollectionSource> &sources,
                                                                const QString &noneText)
{
    QList<CollectionSourcePage::DefaultItem> items;
    items.append({noneText, QString(), true});

    QSet<QString> addedKeys;
    for (const Collection &collection : collections)
    {
        const CollectionSource *source = editedSourceForCollection(collection, sources);
        if (!source)
        {
            continue;
        }
        const QString path = collection.discovered ? collection.canonicalPath : QString();
        const QString key = comboKey(collection.sourceId, path);
        const bool enabled = collection.isWritable() && !source->readOnly;
        items.append({collection.displayName, key, enabled});
        addedKeys.insert(key);
    }

    for (const CollectionSource &source : sources)
    {
        const QString key = comboKey(source.id, QString());
        if (source.type == CollectionSourceType::Vdir && !source.readOnly && !addedKeys.contains(key))
        {
            items.append({source.displayName.isEmpty() ? source.id : source.displayName, key, true});
        }
    }
    return items;
}

} // namespace

DialogAccounts::DialogAccounts(QWidget *parent, const CollectionCatalog *registry)
    : QDialog(parent)
    , ui(new Ui::DialogAccounts)
    , m_registry(registry)
{
    ui->setupUi(this);
    setupCollectionsPage(registry);

    if (QPushButton *applyButton = ui->buttonBox->button(QDialogButtonBox::Apply))
    {
        connect(applyButton, &QPushButton::clicked, this, &DialogAccounts::apply);
    }
    setCollectionsChanged(false);
}

DialogAccounts::~DialogAccounts()
{
    delete ui;
}

bool DialogAccounts::collectionsApplied() const
{
    return m_collectionsApplied;
}

void DialogAccounts::setupCollectionsPage(const CollectionCatalog *registry)
{
    if (!registry)
    {
        return;
    }

    const QList<CollectionSource> calendarSources = registry->calendarSources();
    const QList<CollectionSource> addressBookSources = registry->addressBookSources();
    m_calendarCollections = registry->calendarList();
    m_addressBookCollections = registry->addressBookList();
    m_defaultCalendarId = registry->defaultCalendarId();
    m_defaultCalendarPath = registry->defaultCalendarPath();
    m_defaultAddressBookId = registry->defaultAddressBookId();
    m_defaultAddressBookPath = registry->defaultAddressBookPath();

    m_calendarPage = new CollectionSourcePage(CollectionKind::Calendar, calendarSources, ui->collectionsTabs);
    connectCollectionPage(CollectionKind::Calendar, m_calendarPage);
    ui->collectionsTabs->addTab(m_calendarPage, tr("Calendars"));

    m_addressBookPage = new CollectionSourcePage(CollectionKind::AddressBook, addressBookSources, ui->collectionsTabs);
    connectCollectionPage(CollectionKind::AddressBook, m_addressBookPage);
    ui->collectionsTabs->addTab(m_addressBookPage, tr("Address Books"));

    reloadCollectionsFromRegistry(false);
}

void DialogAccounts::connectCollectionPage(CollectionKind kind, CollectionSourcePage *page)
{
    connect(page, &CollectionSourcePage::addSourceRequested, this, [this, kind]() { addSource(kind); });
    connect(page, &CollectionSourcePage::editSourceRequested, this, [this, kind]() { editSelectedSource(kind); });
    connect(page, &CollectionSourcePage::removeSourceRequested, this, [this, kind]() { removeSelectedSource(kind); });
    connect(page, &CollectionSourcePage::moveSourceRequested, this, [this, kind](int delta) {
        moveSelectedSource(kind, delta);
    });
    connect(page, &CollectionSourcePage::defaultChanged, this, [this]() { setCollectionsChanged(true); });
}

void DialogAccounts::accept()
{
    if (!applyChanges())
    {
        return;
    }

    QDialog::accept();
}

void DialogAccounts::apply()
{
    applyChanges();
}

bool DialogAccounts::applyChanges()
{
    if (m_registry && m_collectionsChanged)
    {
        QString error;
        const QList<CollectionSource> &calendarSources = sourcesForKind(CollectionKind::Calendar);
        const QList<CollectionSource> &addressBookSources = sourcesForKind(CollectionKind::AddressBook);
        QStringList errors;
        if (!validateSources(calendarSources, &error))
        {
            errors.append(tr("%1: %2").arg(tr("Calendars"), error));
        }
        if (!validateSources(addressBookSources, &error))
        {
            errors.append(tr("%1: %2").arg(tr("Address Books"), error));
        }
        if (!errors.isEmpty())
        {
            QMessageBox::warning(this, tr("Organizer"), errors.join(QLatin1Char('\n')));
            return false;
        }

        const QString calendarKey = selectedDefaultKeyForKind(CollectionKind::Calendar);
        const QString addressBookKey = selectedDefaultKeyForKind(CollectionKind::AddressBook);
        m_defaultCalendarId = keyId(calendarKey);
        m_defaultCalendarPath = keyPath(calendarKey);
        m_defaultAddressBookId = keyId(addressBookKey);
        m_defaultAddressBookPath = keyPath(addressBookKey);
        if (!defaultKeyIsWritableCollection(m_calendarCollections, calendarSources, calendarKey) ||
            !defaultKeyIsWritableCollection(m_addressBookCollections, addressBookSources, addressBookKey))
        {
            QMessageBox::warning(this, tr("Organizer"), tr("Defaults must point to writable collections."));
            return false;
        }
        const CollectionSaveResult saveResult = CollectionConfigStore::saveConfiguredSources(calendarSources,
                                                                                             addressBookSources,
                                                                                             m_defaultCalendarId,
                                                                                             m_defaultCalendarPath,
                                                                                             m_defaultAddressBookId,
                                                                                             m_defaultAddressBookPath);
        if (!saveResult.isOk())
        {
            QMessageBox::warning(this,
                                 tr("Organizer"),
                                 tr("Could not save collection settings: %1.")
                                     .arg(QString::fromLatin1(storageStatusName(saveResult.status))));
            return false;
        }
        if (!saveResult.warnings.isEmpty())
        {
            QMessageBox::warning(this, tr("Organizer"), saveResult.warnings.join(QLatin1Char('\n')));
        }
        setCollectionsChanged(false);
        m_collectionsApplied = true;
    }

    return true;
}

void DialogAccounts::refreshDefaultSelector(CollectionKind kind)
{
    CollectionSourcePage *page = pageForKind(kind);
    const QList<Collection> &collections = collectionsForKind(kind);
    const QList<CollectionSource> &sources = sourcesForKind(kind);
    if (!page)
    {
        return;
    }

    const QString current = page->defaultKey();
    page->setDefaultItems(defaultItemsForSources(collections, sources, tr("None")), current);
}

void DialogAccounts::addSource(CollectionKind kind)
{
    CollectionSource source;
    source.kind = kind;
    source.type = CollectionSourceType::Vdir;
    source.color = CollectionUtils::defaultColor(kind);
    if (!editSourceDialog(kind, &source, true))
    {
        return;
    }

    CollectionSourcePage *page = pageForKind(kind);
    if (!page || !page->appendSource(source))
    {
        return;
    }
    sourceConfigurationChanged(kind);
}

void DialogAccounts::editSelectedSource(CollectionKind kind)
{
    CollectionSourcePage *page = pageForKind(kind);
    CollectionSource source;
    if (!page || !page->selectedSource(&source))
    {
        return;
    }

    if (!editSourceDialog(kind, &source, false))
    {
        return;
    }

    if (!page->replaceSelectedSource(source))
    {
        return;
    }
    sourceConfigurationChanged(kind);
}

void DialogAccounts::removeSelectedSource(CollectionKind kind)
{
    CollectionSourcePage *page = pageForKind(kind);
    if (!page || !page->removeSelectedSource())
    {
        return;
    }

    sourceConfigurationChanged(kind);
}

void DialogAccounts::moveSelectedSource(CollectionKind kind, int delta)
{
    CollectionSourcePage *page = pageForKind(kind);
    if (!page || !page->moveSelectedSource(delta))
    {
        return;
    }

    sourceConfigurationChanged(kind);
}

void DialogAccounts::setCollectionsChanged(bool changed)
{
    m_collectionsChanged = changed;
    if (QPushButton *applyButton = ui->buttonBox->button(QDialogButtonBox::Apply))
    {
        applyButton->setEnabled(changed);
    }
}

void DialogAccounts::sourceConfigurationChanged(CollectionKind kind)
{
    setCollectionsChanged(true);
    refreshDefaultSelector(kind);
}

void DialogAccounts::reloadCollectionsFromRegistry(bool updateSources)
{
    if (!m_registry)
    {
        return;
    }

    if (updateSources)
    {
        if (CollectionSourcePage *page = pageForKind(CollectionKind::Calendar))
        {
            page->setSources(m_registry->calendarSources());
        }
        if (CollectionSourcePage *page = pageForKind(CollectionKind::AddressBook))
        {
            page->setSources(m_registry->addressBookSources());
        }
    }

    m_calendarCollections = m_registry->calendarList();
    m_addressBookCollections = m_registry->addressBookList();
    m_defaultCalendarId = m_registry->defaultCalendarId();
    m_defaultCalendarPath = m_registry->defaultCalendarPath();
    m_defaultAddressBookId = m_registry->defaultAddressBookId();
    m_defaultAddressBookPath = m_registry->defaultAddressBookPath();

    refreshDefaultSelector(CollectionKind::Calendar);
    refreshDefaultSelector(CollectionKind::AddressBook);
    selectDefaultKey(CollectionKind::Calendar);
    selectDefaultKey(CollectionKind::AddressBook);
}

void DialogAccounts::selectDefaultKey(CollectionKind kind)
{
    CollectionSourcePage *page = pageForKind(kind);
    if (!page)
    {
        return;
    }

    page->selectDefaultKey(configuredDefaultKeyForKind(kind));
}

bool DialogAccounts::editSourceDialog(CollectionKind kind, CollectionSource *source, bool adding)
{
    DialogAccountSource dialog(kind, *source, adding, this);
    if (dialog.exec() != QDialog::Accepted)
    {
        return false;
    }

    CollectionSource edited = dialog.source();
    edited.id = adding ? suggestedSourceId(edited.displayName, sourcesForKind(kind)) : source->id;

    const bool pathChanged = expandPath(edited.path) != expandPath(displayPathForSource(*source));
    if (!adding && pathChanged && DialogAccountSource::sourceTypeForPath(kind, edited.path) != source->type)
    {
        QMessageBox::warning(
            this,
            tr("Organizer"),
            tr("Changing a source between Vdir and Discover requires removing it and adding a new source."));
        return false;
    }

    if (edited.type == CollectionSourceType::Discover && discoverPathLooksLarge(edited.path, 200))
    {
        const int answer =
            QMessageBox::warning(this,
                                 tr("Organizer"),
                                 tr("This discover path matches a large number of directories. Continue?"),
                                 QMessageBox::Yes | QMessageBox::No,
                                 QMessageBox::No);
        if (answer != QMessageBox::Yes)
        {
            return false;
        }
    }

    if (!adding && edited.type == CollectionSourceType::Vdir && source->type == CollectionSourceType::Vdir &&
        expandPath(edited.path) != expandPath(source->path))
    {
        const int answer = QMessageBox::warning(
            this,
            tr("Organizer"),
            tr("Changing a source path changes which files are shown for this collection. Continue?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (answer != QMessageBox::Yes)
        {
            return false;
        }
    }

    QList<CollectionSource> peers = sourcesForKind(kind);
    if (!adding)
    {
        for (int i = 0; i < peers.size(); ++i)
        {
            if (peers.at(i).id == source->id)
            {
                peers.removeAt(i);
                break;
            }
        }
    }
    edited.valid = true;
    edited.status.clear();
    peers.append(edited);

    QString error;
    if (!validateSources(peers, &error))
    {
        QMessageBox::warning(this, tr("Organizer"), error);
        return false;
    }

    *source = edited;
    return true;
}

bool DialogAccounts::validateSources(const QList<CollectionSource> &sources, QString *error) const
{
    error->clear();

    QSet<QString> names;
    QSet<QString> paths;
    for (const CollectionSource &source : sources)
    {
        if (!source.valid)
        {
            *error = tr("Fix or remove source %1 before saving: %2").arg(source.id, source.status);
            return false;
        }

        if (source.displayName.trimmed().isEmpty())
        {
            *error = tr("Source name cannot be empty.");
            return false;
        }
        const QString foldedName = source.displayName.toCaseFolded();
        if (names.contains(foldedName))
        {
            *error = tr("Duplicate source name: %1").arg(source.displayName);
            return false;
        }
        names.insert(foldedName);

        if (!source.color.isEmpty() && CollectionUtils::normalizedHexColor(source.color).isEmpty())
        {
            *error = tr("Invalid color for %1. Use #RRGGBB.").arg(source.displayName);
            return false;
        }

        if (source.path.trimmed().isEmpty())
        {
            *error = tr("Source path cannot be empty.");
            return false;
        }
        if (hasWildcard(source.path))
        {
            *error = tr("Source path cannot contain wildcard characters: %1").arg(source.path);
            return false;
        }
        if (source.type == CollectionSourceType::Vdir)
        {
            const QString path = expandPath(source.path);
            QFileInfo info(path);
            if (!info.exists() || !info.isDir())
            {
                *error = tr("Explicit vdir path must already exist: %1").arg(source.path);
                return false;
            }
            const QString canonical = info.canonicalFilePath();
            const QString identity = canonical.isEmpty() ? info.absoluteFilePath() : canonical;
            if (paths.contains(identity))
            {
                *error = tr("Duplicate vdir path: %1").arg(source.path);
                return false;
            }
            paths.insert(identity);
        }
    }

    return true;
}

const QList<CollectionSource> &DialogAccounts::sourcesForKind(CollectionKind kind) const
{
    static const QList<CollectionSource> emptySources;
    CollectionSourcePage *page = pageForKind(kind);
    return page ? page->sources() : emptySources;
}

const QList<Collection> &DialogAccounts::collectionsForKind(CollectionKind kind) const
{
    return kind == CollectionKind::Calendar ? m_calendarCollections : m_addressBookCollections;
}

QString DialogAccounts::configuredDefaultKeyForKind(CollectionKind kind) const
{
    return kind == CollectionKind::Calendar ? comboKey(m_defaultCalendarId, m_defaultCalendarPath)
                                            : comboKey(m_defaultAddressBookId, m_defaultAddressBookPath);
}

QString DialogAccounts::selectedDefaultKeyForKind(CollectionKind kind) const
{
    CollectionSourcePage *page = pageForKind(kind);
    return page ? page->defaultKey() : QString();
}

CollectionSourcePage *DialogAccounts::pageForKind(CollectionKind kind) const
{
    return kind == CollectionKind::Calendar ? m_calendarPage : m_addressBookPage;
}
