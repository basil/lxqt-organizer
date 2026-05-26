#ifndef TASKLISTMODEL_H
#define TASKLISTMODEL_H

#include "calendarsnapshot.h"

#include <QAbstractTableModel>
#include <QList>

#include <functional>

struct TaskListRow
{
    TaskDisplaySnapshot display;
    TaskSnapshot edit;
};

class TaskListModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    using CollectionSummaryProvider = std::function<CollectionSummary(const QString &)>;

    explicit TaskListModel(QObject *parent = nullptr);

    void setCollectionSummaryProvider(CollectionSummaryProvider provider);
    void setTaskSnapshots(const QList<TaskSnapshot> &tasks);
    TaskSnapshot getTaskSnapshot(int index) const;
    bool replaceTaskSnapshot(int row, const TaskSnapshot &task);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

Q_SIGNALS:
    void taskCompletionChanged(int row, const TaskSnapshot &task);
    void taskTitleChanged(int row, const TaskSnapshot &task);

private:
    CollectionSummary collectionSummary(const QString &collectionId) const;

    QList<TaskListRow> m_tasks;
    CollectionSummaryProvider m_collectionSummaryProvider;
};

#endif // TASKLISTMODEL_H
