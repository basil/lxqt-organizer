#include "tasklistmodel.h"

#include "collectionuiutils.h"

#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QFont>
#include <QLocale>
#include <QSize>
#include <QStringList>

#include <utility>

namespace {

TaskListRow taskRow(const TaskSnapshot &task, const CollectionSummary &collection)
{
    return {CalendarSnapshot::taskDisplaySnapshot(task, collection), CalendarSnapshot::cloneTaskSnapshot(task)};
}

QList<TaskListRow> taskRows(const QList<TaskSnapshot> &tasks, const TaskListModel::CollectionSummaryProvider &provider)
{
    QList<TaskListRow> rows;
    rows.reserve(tasks.size());
    for (const TaskSnapshot &task : tasks)
    {
        const CollectionSummary collection = provider ? provider(task.storage.collectionId)
                                                      : CollectionSummary{task.storage.collectionId, {}, {}, false};
        rows.append(taskRow(task, collection));
    }
    return rows;
}

QString taskTitle(const TaskDisplaySnapshot &task)
{
    const QString summary = task.summary.trimmed();
    return summary.isEmpty() ? TaskListModel::tr("Untitled") : summary;
}

QString taskDueText(const TaskDisplaySnapshot &task)
{
    const QDateTime due = task.hasDue ? task.due : QDateTime();
    if (!due.isValid())
    {
        return QString();
    }
    return QLocale::system().toString(due.date(), QLocale::ShortFormat);
}

} // namespace

TaskListModel::TaskListModel(QObject *parent)
    : QAbstractTableModel(parent)
{}

void TaskListModel::setCollectionSummaryProvider(CollectionSummaryProvider provider)
{
    m_collectionSummaryProvider = std::move(provider);
    if (!m_tasks.isEmpty())
    {
        Q_EMIT dataChanged(index(0, 0), index(m_tasks.size() - 1, columnCount() - 1));
    }
}

void TaskListModel::setTaskSnapshots(const QList<TaskSnapshot> &tasks)
{
    beginResetModel();
    m_tasks = taskRows(tasks, m_collectionSummaryProvider);
    endResetModel();
}

TaskSnapshot TaskListModel::getTaskSnapshot(int index) const
{
    return CalendarSnapshot::cloneTaskSnapshot(m_tasks.value(index).edit);
}

bool TaskListModel::replaceTaskSnapshot(int row, const TaskSnapshot &task)
{
    if (row < 0 || row >= m_tasks.size())
    {
        return false;
    }

    m_tasks[row] = taskRow(task, collectionSummary(task.storage.collectionId));
    Q_EMIT dataChanged(index(row, 0), index(row, columnCount() - 1));
    return true;
}

CollectionSummary TaskListModel::collectionSummary(const QString &collectionId) const
{
    return m_collectionSummaryProvider ? m_collectionSummaryProvider(collectionId)
                                       : CollectionSummary{collectionId, {}, {}, false};
}

int TaskListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tasks.size();
}

int TaskListModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 3;
}

QVariant TaskListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tasks.size())
    {
        return {};
    }

    const TaskDisplaySnapshot &task = m_tasks.at(index.row()).display;
    const bool completed = task.completed;

    if (role == Qt::DisplayRole || role == Qt::EditRole)
    {
        switch (index.column())
        {
        case 0:
            return QString();
        case 1:
            return taskTitle(task);
        case 2:
            return QString();
        default:
            return {};
        }
    }

    if (role == Qt::UserRole)
    {
        switch (index.column())
        {
        case 0:
            return completed;
        case 1:
            return taskTitle(task).toCaseFolded();
        case 2:
            return task.collection.displayName.toCaseFolded();
        default:
            return {};
        }
    }

    if (role == Qt::CheckStateRole && index.column() == 0)
    {
        return completed ? Qt::Checked : Qt::Unchecked;
    }

    if (role == Qt::DecorationRole && index.column() == 2)
    {
        return CollectionUiUtils::colorDecoration(task.collection.color);
    }

    if (role == Qt::ForegroundRole && completed)
    {
        return QBrush(QColor(Qt::gray));
    }

    if (role == Qt::FontRole && completed && index.column() != 0)
    {
        QFont font;
        font.setStrikeOut(true);
        return font;
    }

    if (role == Qt::TextAlignmentRole && index.column() == 0)
    {
        return Qt::AlignCenter;
    }

    if (role == Qt::SizeHintRole && index.column() == 0)
    {
        return QSize(34, 0);
    }

    if (role == Qt::ToolTipRole)
    {
        QStringList details;
        details.append(tr("Task: %1").arg(taskTitle(task)));
        if (!taskDueText(task).isEmpty())
        {
            details.append(tr("Due: %1").arg(taskDueText(task)));
        }
        const QString collectionLine = CollectionUiUtils::tooltipLine(task.collection.displayName);
        if (!collectionLine.isEmpty())
        {
            details.append(collectionLine);
        }
        if (!task.description.trimmed().isEmpty())
        {
            details.append(task.description.trimmed());
        }
        return details.join(QLatin1Char('\n'));
    }

    return {};
}

bool TaskListModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tasks.size())
    {
        return false;
    }
    TaskSnapshot task = CalendarSnapshot::cloneTaskSnapshot(m_tasks[index.row()].edit);
    if (task.todo.isNull())
    {
        return false;
    }

    if (index.column() == 0 && role == Qt::CheckStateRole)
    {
        const TaskSnapshot updatedTask =
            CalendarSnapshot::taskSnapshotWithCompleted(task, value.toInt() == Qt::Checked);
        Q_EMIT taskCompletionChanged(index.row(), updatedTask);
        return true;
    }

    if (index.column() == 1 && role == Qt::EditRole)
    {
        const TaskSnapshot updatedTask = CalendarSnapshot::taskSnapshotWithSummary(task, value.toString().trimmed());
        Q_EMIT taskTitleChanged(index.row(), updatedTask);
        return true;
    }

    return false;
}

Qt::ItemFlags TaskListModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags itemFlags = QAbstractTableModel::flags(index);
    if (index.isValid() && index.column() == 0)
    {
        itemFlags |= Qt::ItemIsUserCheckable;
    }
    if (index.isValid() && index.column() == 1)
    {
        itemFlags |= Qt::ItemIsEditable;
    }
    return itemFlags;
}

QVariant TaskListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
    {
        return {};
    }

    switch (section)
    {
    case 0:
        return tr("Done");
    case 1:
        return tr("Task");
    case 2:
        return tr("Collection");
    default:
        return {};
    }
}
