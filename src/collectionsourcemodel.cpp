#include "collectionsourcemodel.h"

#include "collectionutils.h"

#include <QColor>

CollectionSourceModel::CollectionSourceModel(QObject *parent)
    : QAbstractTableModel(parent)
{}

void CollectionSourceModel::setSources(const QList<CollectionSource> &sources)
{
    beginResetModel();
    m_sources = sources;
    endResetModel();
}

const QList<CollectionSource> &CollectionSourceModel::sources() const
{
    return m_sources;
}

const CollectionSource *CollectionSourceModel::sourceAt(int row) const
{
    if (row < 0 || row >= m_sources.size())
    {
        return nullptr;
    }
    return &m_sources.at(row);
}

bool CollectionSourceModel::appendSource(const CollectionSource &source)
{
    const int row = m_sources.size();
    beginInsertRows(QModelIndex(), row, row);
    m_sources.append(source);
    endInsertRows();
    return true;
}

bool CollectionSourceModel::replaceSource(int row, const CollectionSource &source)
{
    if (row < 0 || row >= m_sources.size())
    {
        return false;
    }

    m_sources[row] = source;
    Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
    return true;
}

bool CollectionSourceModel::removeSource(int row)
{
    if (row < 0 || row >= m_sources.size())
    {
        return false;
    }

    beginRemoveRows(QModelIndex(), row, row);
    m_sources.removeAt(row);
    endRemoveRows();
    return true;
}

bool CollectionSourceModel::moveSource(int row, int destination)
{
    if (row < 0 || row >= m_sources.size() || destination < 0 || destination >= m_sources.size() || row == destination)
    {
        return false;
    }

    const int destinationChild = destination > row ? destination + 1 : destination;
    if (!beginMoveRows(QModelIndex(), row, row, QModelIndex(), destinationChild))
    {
        return false;
    }
    m_sources.move(row, destination);
    endMoveRows();
    return true;
}

int CollectionSourceModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
    {
        return 0;
    }
    return m_sources.size();
}

int CollectionSourceModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant CollectionSourceModel::data(const QModelIndex &index, int role) const
{
    const CollectionSource *source = sourceAt(index.row());
    if (!index.isValid() || !source)
    {
        return QVariant();
    }

    if (role == ColorRole && index.column() == ColorColumn)
    {
        const QString normalized = CollectionUtils::normalizedHexColor(source->color);
        return normalized.isEmpty() ? QVariant() : QColor(normalized);
    }

    if (role == Qt::TextAlignmentRole && (index.column() == ColorColumn || index.column() == TypeColumn ||
                                          index.column() == ReadOnlyColumn || index.column() == IgnoreAlarmsColumn))
    {
        return Qt::AlignCenter;
    }

    if (role == Qt::ToolTipRole && index.column() == IgnoreAlarmsColumn)
    {
        if (source->kind != CollectionKind::Calendar)
        {
            return tr("Only calendar sources can have appointment alarms.");
        }
        return source->ignoreAlarms ? tr("Appointment alarms from this source are ignored.")
                                    : tr("Appointment alarms from this source are enabled.");
    }

    if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
    {
        return QVariant();
    }

    switch (index.column())
    {
    case ColorColumn: {
        const QString normalized = CollectionUtils::normalizedHexColor(source->color);
        return normalized.isEmpty() ? tr("Default") : normalized;
    }
    case NameColumn:
        return source->displayName.isEmpty() ? source->id : source->displayName;
    case PathColumn:
        return source->path;
    case TypeColumn:
        return source->type == CollectionSourceType::Vdir ? tr("Vdir") : tr("Discover");
    case ReadOnlyColumn:
        return source->readOnly ? tr("Yes") : tr("No");
    case IgnoreAlarmsColumn:
        if (source->kind != CollectionKind::Calendar)
        {
            return tr("N/A");
        }
        return source->ignoreAlarms ? tr("Ignored") : tr("Enabled");
    case StatusColumn:
        return source->status.isEmpty() ? tr("Ready") : source->status;
    default:
        return QVariant();
    }
}

Qt::ItemFlags CollectionSourceModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QVariant CollectionSourceModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
    {
        return QVariant();
    }

    switch (section)
    {
    case ColorColumn:
        return tr("Color");
    case NameColumn:
        return tr("Name");
    case PathColumn:
        return tr("Path");
    case TypeColumn:
        return tr("Type");
    case ReadOnlyColumn:
        return tr("Read-only");
    case IgnoreAlarmsColumn:
        return tr("Alarms");
    case StatusColumn:
        return tr("Status");
    default:
        return QVariant();
    }
}
