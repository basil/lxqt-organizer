#include "vdir.h"

#include "collectionutils.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMutexLocker>
#include <QSaveFile>
#include <QStringConverter>
#include <QStringList>
#include <QTemporaryFile>
#include <QTextStream>
#include <QUuid>

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>

namespace {

bool isUidSafe(const QString &uid)
{
    static const QString safeChars =
        QStringLiteral("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-+@");

    if (uid.isEmpty())
    {
        return false;
    }

    for (const QChar ch : uid)
    {
        if (!safeChars.contains(ch))
        {
            return false;
        }
    }
    return true;
}

QString safeHrefStem(const QString &uid)
{
    if (isUidSafe(uid))
    {
        return uid;
    }

    const QByteArray digest = QCryptographicHash::hash(uid.toUtf8(), QCryptographicHash::Sha1);
    return QString::fromLatin1(digest.toHex());
}

QString safeHrefStemForExtension(const QString &uid, const QString &extension)
{
    if (uid.isEmpty())
    {
        return Vdir::randomUid();
    }

    QString stem = safeHrefStem(uid);
    const QString href = stem + QLatin1Char('.') + extension;
    if (QFile::encodeName(href).size() > 240)
    {
        const QByteArray digest = QCryptographicHash::hash(uid.toUtf8(), QCryptographicHash::Sha1);
        stem = QString::fromLatin1(digest.toHex());
    }
    return stem;
}

bool syncParentDirectory(const QString &path);
StorageStatus writeFailureStatus(const QString &path);
StorageStatus createFailureStatus(const QString &path);
using CollectionUtils::normalizedHexColor;

Q_LOGGING_CATEGORY(storageLog, "lxqt.organizer.storage")

StorageStatus writeTextFile(const QString &path, const QString &text)
{
    QSaveFile file(path);
    if (!file.open(QFile::WriteOnly))
    {
        qWarning() << "Could not write" << path << file.errorString();
        return QFileInfo::exists(path) ? writeFailureStatus(path) : createFailureStatus(path);
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << text;
    stream.flush();
    if (stream.status() != QTextStream::Ok)
    {
        qWarning() << "Could not write" << path << file.errorString();
        return QFileInfo::exists(path) ? writeFailureStatus(path) : createFailureStatus(path);
    }
    if (!file.commit())
    {
        qWarning() << "Could not commit" << path << file.errorString();
        return QFileInfo::exists(path) ? writeFailureStatus(path) : createFailureStatus(path);
    }
    return syncParentDirectory(path) ? StorageStatus::Ok : StorageStatus::IoError;
}

bool syncParentDirectory(const QString &path)
{
    const QByteArray dirPath = QFile::encodeName(QFileInfo(path).absolutePath());
    int flags = O_RDONLY;
#ifdef O_DIRECTORY
    flags |= O_DIRECTORY;
#endif
    const int fd = ::open(dirPath.constData(), flags);
    if (fd < 0)
    {
        qWarning() << "Could not open parent directory for" << path;
        return false;
    }

    const bool success = ::fsync(fd) == 0;
    ::close(fd);
    if (!success)
    {
        qWarning() << "Could not sync parent directory for" << path;
    }
    return success;
}

StorageStatus writeFailureStatus(const QString &path)
{
    if (!QFileInfo::exists(path))
    {
        return StorageStatus::NotFound;
    }

    const QFileInfo target(path);
    const QFileInfo parent(target.absolutePath());
    if (!target.isWritable() || !parent.isWritable())
    {
        return StorageStatus::ReadOnly;
    }
    return StorageStatus::IoError;
}

StorageStatus createFailureStatus(const QString &path)
{
    if (QFileInfo::exists(path))
    {
        return StorageStatus::Conflict;
    }

    const QFileInfo parent(QFileInfo(path).absolutePath());
    return parent.isWritable() ? StorageStatus::IoError : StorageStatus::ReadOnly;
}

bool writeAll(int fd, const QByteArray &data)
{
    const char *next = data.constData();
    qsizetype remaining = data.size();
    while (remaining > 0)
    {
        const ssize_t written = ::write(fd, next, static_cast<size_t>(remaining));
        if (written < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            return false;
        }
        if (written == 0)
        {
            return false;
        }
        next += written;
        remaining -= written;
    }
    return true;
}

bool writeAndSyncFileDescriptor(int fd, const QByteArray &content, const QString &path)
{
    if (!writeAll(fd, content))
    {
        qWarning() << "Could not write" << path << QString::fromLocal8Bit(strerror(errno));
        return false;
    }
    if (::fsync(fd) != 0)
    {
        qWarning() << "Could not sync" << path << QString::fromLocal8Bit(strerror(errno));
        return false;
    }
    return true;
}

bool writeNewTextFile(const QString &path, const QString &text)
{
    const QFileInfo target(path);
    QTemporaryFile file(target.dir().filePath(QStringLiteral(".%1.XXXXXX.tmp").arg(target.fileName())));
    file.setAutoRemove(true);
    if (!file.open())
    {
        qWarning() << "Could not create temporary vdir item for" << path << file.errorString();
        return false;
    }

    const QByteArray content = text.toUtf8();
    if (file.handle() < 0 || !writeAndSyncFileDescriptor(file.handle(), content, path))
    {
        qWarning() << "Could not write" << path << file.errorString();
        file.remove();
        return false;
    }
    file.close();

    const QByteArray temporaryPath = QFile::encodeName(file.fileName());
    const QByteArray targetPath = QFile::encodeName(path);
    if (::link(temporaryPath.constData(), targetPath.constData()) != 0)
    {
        const int linkError = errno;
        if (linkError == EEXIST)
        {
            qWarning() << "Could not create" << path << "because it already exists";
        }
        else
        {
            qWarning() << "Could not create" << path << "from" << file.fileName()
                       << QString::fromLocal8Bit(strerror(linkError));
        }
        return false;
    }
    if (!syncParentDirectory(path))
    {
        QFile::remove(path);
        file.remove();
        return false;
    }

    file.remove();
    return true;
}

QString normalizeVdirTextLineEndings(const QString &text)
{
    QString normalized;
    normalized.reserve(text.size() + 16);
    for (qsizetype i = 0; i < text.size(); ++i)
    {
        const QChar ch = text.at(i);
        if (ch == QLatin1Char('\r'))
        {
            if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n'))
            {
                normalized += QStringLiteral("\r\n");
                ++i;
            }
            else
            {
                normalized += QStringLiteral("\r\n");
            }
        }
        else if (ch == QLatin1Char('\n'))
        {
            normalized += QStringLiteral("\r\n");
        }
        else
        {
            normalized += ch;
        }
    }
    return normalized;
}

QString contentEtag(const QString &path)
{
    const QByteArray encodedPath = QFile::encodeName(path);
    int fd = -1;
    do
    {
        fd = ::open(encodedPath.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0)
    {
        return QString();
    }

    struct stat status;
    if (::fstat(fd, &status) != 0 || !S_ISREG(status.st_mode))
    {
        ::close(fd);
        return QString();
    }

    QFile file;
    if (!file.open(fd, QFile::ReadOnly, QFileDevice::AutoCloseHandle))
    {
        ::close(fd);
        return QString();
    }

    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
    {
        return QString();
    }
    return QString::fromLatin1(hash.result().toHex());
}

} // namespace

Vdir::Vdir(const QString &path, const QString &extension, const QString &displayName, const QString &color)
    : m_path(path)
    , m_extension(extension.startsWith(QLatin1Char('.')) ? extension.mid(1) : extension)
    , m_displayName(displayName)
    , m_color(color)
{}

StorageStatus Vdir::ensure()
{
    const StorageStatus directoryStatus = ensureDirectory();
    if (directoryStatus != StorageStatus::Ok)
    {
        return directoryStatus;
    }
    return ensureMetadata();
}

StorageStatus Vdir::ensureDirectory()
{
    if (QFileInfo(m_path).isDir())
    {
        return StorageStatus::Ok;
    }

    QDir dir;
    if (!dir.mkpath(m_path))
    {
        qWarning() << "Could not create vdir" << m_path;
        const QFileInfo parent(QFileInfo(m_path).absolutePath());
        return parent.isWritable() ? StorageStatus::IoError : StorageStatus::ReadOnly;
    }
    return StorageStatus::Ok;
}

StorageStatus Vdir::ensureMetadata()
{
    const QDir collection(m_path);
    const QString displayNameFile = collection.filePath(QStringLiteral("displayname"));
    const QString colorFile = collection.filePath(QStringLiteral("color"));
    const QString normalizedColor = normalizedHexColor(m_color);

    if (!QFileInfo::exists(displayNameFile))
    {
        const StorageStatus status = writeMetadata(QStringLiteral("displayname"), m_displayName);
        if (status != StorageStatus::Ok)
        {
            return status;
        }
    }
    if (!normalizedColor.isEmpty() && !QFileInfo::exists(colorFile))
    {
        const StorageStatus status = writeMetadata(QStringLiteral("color"), normalizedColor);
        if (status != StorageStatus::Ok)
        {
            return status;
        }
    }

    return StorageStatus::Ok;
}

QString Vdir::path() const
{
    return m_path;
}

QString Vdir::displayName() const
{
    return m_displayName;
}

QString Vdir::color() const
{
    return m_color;
}

QString Vdir::readMetadata(const QString &name) const
{
    if (!isSafeMetadataName(name))
    {
        return QString();
    }

    QFile file(QDir(m_path).filePath(name));
    if (!file.open(QFile::ReadOnly))
    {
        return QString();
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    return stream.readAll().trimmed();
}

StorageStatus Vdir::writeMetadata(const QString &name, const QString &value) const
{
    if (!isSafeMetadataName(name))
    {
        return StorageStatus::InvalidHref;
    }

    return writeTextFile(QDir(m_path).filePath(name), value.trimmed() + QLatin1Char('\n'));
}

QList<Vdir::ItemState> Vdir::itemStates() const
{
    QDir dir(m_path);
    const qint64 directoryLastModifiedMsecs = QFileInfo(m_path).lastModified().toMSecsSinceEpoch();
    // Correctness does not depend on timestamp precision: every local mutator
    // calls forgetItemStates(), so the mtime only avoids rescanning unchanged dirs.
    {
        QMutexLocker locker(&m_itemStatesCacheMutex);
        if (m_itemStatesCache.directoryLastModifiedMsecs == directoryLastModifiedMsecs)
        {
            return m_itemStatesCache.states;
        }
    }

    const QFileInfoList files = dir.entryInfoList(
        QStringList{QStringLiteral("*.%1").arg(m_extension)}, QDir::Files | QDir::Hidden | QDir::Readable, QDir::Name);
    QList<ItemState> result;
    for (const QFileInfo &file : files)
    {
        const QString href = file.fileName();
        result.append(ItemState{href, etagForFile(href, file)});
    }
    {
        QMutexLocker locker(&m_itemStatesCacheMutex);
        m_itemStatesCache = CachedItemStates{directoryLastModifiedMsecs, result};
    }
    return result;
}

QString Vdir::hrefForUid(const QString &uid) const
{
    const QString stem = safeHrefStemForExtension(uid, m_extension);
    return stem + QLatin1Char('.') + m_extension;
}

StorageStatus Vdir::createItem(const QString &href, const QString &text, QString *etag) const
{
    const StorageStatus status = mutateItem(href, [this, &href, &text](const QString &path) {
        if (hasCaseInsensitiveHrefCollision(href))
        {
            return StorageStatus::Conflict;
        }

        const QString normalizedText = normalizeVdirTextLineEndings(text);
        return writeNewTextFile(path, normalizedText) ? StorageStatus::Ok : createFailureStatus(path);
    });
    if (status != StorageStatus::Ok)
    {
        return status;
    }
    if (etag)
    {
        const EtagReadResult etagResult = etagForHrefResult(href);
        *etag = etagResult.etag;
        if (!etagResult.isOk())
        {
            return etagResult.status == StorageStatus::Ok ? StorageStatus::IoError : etagResult.status;
        }
    }
    return StorageStatus::Ok;
}

StorageStatus Vdir::updateItem(const QString &href, const QString &text, const QString &etag, QString *newEtag) const
{
    if (etag.isEmpty())
    {
        return StorageStatus::Conflict;
    }

    QString pathForNewEtag;
    const StorageStatus writeStatus = mutateItem(href, [&pathForNewEtag, &text, &etag](const QString &path) {
        const QString currentEtag = contentEtag(path);
        if (currentEtag.isEmpty())
        {
            return QFileInfo::exists(path) ? StorageStatus::IoError : StorageStatus::NotFound;
        }
        if (currentEtag != etag)
        {
            return StorageStatus::Conflict;
        }

        const StorageStatus status = writeTextFile(path, normalizeVdirTextLineEndings(text));
        if (status == StorageStatus::Ok)
        {
            pathForNewEtag = path;
        }
        return status;
    });
    if (writeStatus != StorageStatus::Ok)
    {
        return writeStatus;
    }
    if (newEtag)
    {
        *newEtag = contentEtag(pathForNewEtag);
        if (newEtag->isEmpty())
        {
            return StorageStatus::IoError;
        }
        rememberEtag(href, QFileInfo(pathForNewEtag), *newEtag);
    }
    return StorageStatus::Ok;
}

Vdir::ReadItemResult Vdir::readItemWithEtag(const QString &href) const
{
    const QString path = pathForHref(href);
    if (path.isEmpty())
    {
        return StorageStatus::InvalidHref;
    }

    const QByteArray encodedPath = QFile::encodeName(path);
    int fd = -1;
    do
    {
        fd = ::open(encodedPath.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0)
    {
        const int openError = errno;
        qWarning() << "Could not read" << path << QString::fromLocal8Bit(strerror(errno));
        if (openError == ENOENT)
        {
            return StorageStatus::NotFound;
        }
        if (openError == EACCES || openError == EPERM)
        {
            return StorageStatus::ReadOnly;
        }
        return StorageStatus::IoError;
    }

    struct stat status;
    if (::fstat(fd, &status) != 0 || !S_ISREG(status.st_mode))
    {
        ::close(fd);
        return StorageStatus::NotFound;
    }

    QFile file;
    if (!file.open(fd, QFile::ReadOnly, QFileDevice::AutoCloseHandle))
    {
        ::close(fd);
        qWarning() << "Could not read" << path << file.errorString();
        return StorageStatus::IoError;
    }

    const QByteArray content = file.readAll();
    if (file.error() != QFileDevice::NoError)
    {
        qWarning() << "Could not read" << path << file.errorString();
        return StorageStatus::IoError;
    }

    const QByteArray digest = QCryptographicHash::hash(content, QCryptographicHash::Sha256);
    return ReadItem{QString::fromUtf8(content), QString::fromLatin1(digest.toHex())};
}

StorageStatus Vdir::removeItem(const QString &href, const QString &etag) const
{
    if (etag.isEmpty())
    {
        return StorageStatus::Conflict;
    }

    return mutateItem(href, [&etag](const QString &path) {
        const QString currentEtag = contentEtag(path);
        if (currentEtag.isEmpty())
        {
            return QFileInfo::exists(path) ? StorageStatus::IoError : StorageStatus::NotFound;
        }
        if (currentEtag != etag)
        {
            return StorageStatus::Conflict;
        }
        if (!QFile::remove(path))
        {
            return writeFailureStatus(path);
        }
        return syncParentDirectory(path) ? StorageStatus::Ok : StorageStatus::IoError;
    });
}

QString Vdir::etagForHref(const QString &href) const
{
    return etagForHrefResult(href).etag;
}

Vdir::EtagReadResult Vdir::etagForHrefResult(const QString &href) const
{
    const QString path = pathForHref(href);
    if (path.isEmpty())
    {
        return EtagReadResult{QString(), StorageStatus::InvalidHref};
    }
    return etagForFileResult(href, QFileInfo(path));
}

QString Vdir::etagForFile(const QString &href, const QFileInfo &file) const
{
    return etagForFileResult(href, file).etag;
}

Vdir::EtagReadResult Vdir::etagForFileResult(const QString &href, const QFileInfo &file) const
{
    if (!file.exists() || !file.isFile())
    {
        forgetEtag(href);
        return EtagReadResult{QString(), StorageStatus::NotFound};
    }

    const qint64 size = file.size();
    const qint64 lastModifiedMsecs = file.lastModified().toMSecsSinceEpoch();
    {
        QMutexLocker locker(&m_etagCacheMutex);
        const auto cached = m_etagCache.constFind(href);
        if (cached != m_etagCache.constEnd() && cached->size == size && cached->lastModifiedMsecs == lastModifiedMsecs)
        {
            return EtagReadResult{cached->etag, StorageStatus::Ok};
        }
    }

    // SHA-256 outside the mutex; cache hits above avoid this cost on the
    // hot list-view refresh path.
    const QString etag = contentEtag(file.filePath());
    const EtagReadResult result{
        etag,
        etag.isEmpty()
            ? (QFileInfo::exists(file.filePath()) ? StorageStatus::IoError : StorageStatus::NotFound)
            : StorageStatus::Ok};

    QMutexLocker locker(&m_etagCacheMutex);
    if (!etag.isEmpty())
    {
        rememberEtagLocked(href, file, etag);
    }
    else
    {
        forgetEtagLocked(href);
    }
    return result;
}

void Vdir::rememberEtag(const QString &href, const QFileInfo &file, const QString &etag) const
{
    if (!href.isEmpty() && file.exists() && !etag.isEmpty())
    {
        QMutexLocker locker(&m_etagCacheMutex);
        rememberEtagLocked(href, file, etag);
    }
}

void Vdir::rememberEtagLocked(const QString &href, const QFileInfo &file, const QString &etag) const
{
    m_etagCache.insert(href, CachedEtag{file.size(), file.lastModified().toMSecsSinceEpoch(), etag});
}

void Vdir::forgetEtag(const QString &href) const
{
    QMutexLocker locker(&m_etagCacheMutex);
    forgetEtagLocked(href);
}

void Vdir::forgetEtagLocked(const QString &href) const
{
    m_etagCache.remove(href);
}

void Vdir::forgetItemStates() const
{
    QMutexLocker locker(&m_itemStatesCacheMutex);
    m_itemStatesCache = CachedItemStates{};
}

void Vdir::forgetItemCaches(const QString &href) const
{
    forgetEtag(href);
    forgetItemStates();
}

bool Vdir::isSafeHref(const QString &href, const QString &extension)
{
    if (href.isEmpty() || href == QLatin1String(".") || href == QLatin1String(".."))
    {
        return false;
    }
    if (QFileInfo(href).fileName() != href || href.contains(QLatin1Char('/')) || href.contains(QLatin1Char('\\')))
    {
        return false;
    }
    if (!extension.isEmpty())
    {
        const QString normalized = extension.startsWith(QLatin1Char('.')) ? extension.mid(1) : extension;
        if (QFileInfo(href).suffix().compare(normalized, Qt::CaseSensitive) != 0)
        {
            return false;
        }
    }
    return true;
}

bool Vdir::isSafeMetadataName(const QString &name)
{
    return isSafeHref(name) && !name.contains(QLatin1Char('.'));
}

QString Vdir::randomUid()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString Vdir::pathForHref(const QString &href) const
{
    if (!isSafeHref(href, m_extension))
    {
        qWarning() << "Rejected unsafe vdir href" << href;
        return QString();
    }
    return QDir(m_path).filePath(href);
}

bool Vdir::hasCaseInsensitiveHrefCollision(const QString &href) const
{
    const QList<ItemState> states = itemStates();
    for (const ItemState &state : states)
    {
        const QString existing = state.href;
        if (existing.compare(href, Qt::CaseInsensitive) == 0 && existing != href)
        {
            qCDebug(storageLog) << "Rejected vdir href case collision" << href << "with" << existing;
            return true;
        }
    }
    return false;
}
