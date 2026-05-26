#include "collectionutils.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

namespace CollectionUtils {

namespace {

bool isHexDigit(QChar ch)
{
    ch = ch.toUpper();
    return (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) || (ch >= QLatin1Char('A') && ch <= QLatin1Char('F'));
}

} // namespace

QString extensionForKind(CollectionKind kind)
{
    return kind == CollectionKind::Calendar ? QStringLiteral("ics") : QStringLiteral("vcf");
}

QString defaultColor(CollectionKind kind)
{
    return kind == CollectionKind::Calendar ? QStringLiteral("#51BAF2") : QStringLiteral("#77B255");
}

QString kindName(CollectionKind kind)
{
    return kind == CollectionKind::Calendar ? QStringLiteral("calendar") : QStringLiteral("address book");
}

QString expandPath(const QString &path)
{
    QString result = path.trimmed();
    if (result == QLatin1String("~") || result.startsWith(QLatin1String("~/")))
    {
        result.replace(0, 1, QDir::homePath());
    }

    static const QRegularExpression variable(QStringLiteral("\\$\\{?([A-Za-z_][A-Za-z0-9_]*)\\}?"));
    int offset = 0;
    QRegularExpressionMatch match = variable.match(result, offset);
    while (match.hasMatch())
    {
        const int replacementStart = match.capturedStart(0);
        const QString replacement = QString::fromLocal8Bit(qgetenv(match.captured(1).toLocal8Bit().constData()));
        result.replace(match.capturedStart(0), match.capturedLength(0), replacement);
        offset = replacementStart + replacement.size();
        match = variable.match(result, offset);
    }
    return QDir::cleanPath(result);
}

QString pathIdentity(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists())
    {
        return QString();
    }
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

bool directoryLooksLikeVdir(const QString &path, CollectionKind kind)
{
    const QDir dir(path);
    if (!dir.exists())
    {
        return false;
    }

    const QStringList metadataFiles = {
        QStringLiteral("color"),
        QStringLiteral("description"),
        QStringLiteral("displayname"),
        QStringLiteral("order"),
    };
    for (const QString &metadataFile : metadataFiles)
    {
        if (QFileInfo(dir.filePath(metadataFile)).isFile())
        {
            return true;
        }
    }

    return !dir.entryList(QStringList{QStringLiteral("*.%1").arg(extensionForKind(kind))},
                          QDir::Files | QDir::Hidden | QDir::Readable)
                .isEmpty();
}

QString normalizedHexColor(const QString &color)
{
    const QString trimmed = color.trimmed();
    if (trimmed.size() != 7 || trimmed.at(0) != QLatin1Char('#'))
    {
        return QString();
    }
    for (int i = 1; i < trimmed.size(); ++i)
    {
        if (!isHexDigit(trimmed.at(i)))
        {
            return QString();
        }
    }
    return trimmed.toUpper();
}

} // namespace CollectionUtils
