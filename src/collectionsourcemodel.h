#ifndef COLLECTIONSOURCEMODEL_H
#define COLLECTIONSOURCEMODEL_H

#include "collectiontypes.h"

#include <QAbstractTableModel>

class CollectionSourceModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column
    {
        ColorColumn,
        NameColumn,
        PathColumn,
        TypeColumn,
        ReadOnlyColumn,
        IgnoreAlarmsColumn,
        StatusColumn,
        ColumnCount
    };

    enum Role
    {
        ColorRole = Qt::UserRole + 1
    };

    explicit CollectionSourceModel(QObject *parent = nullptr);

    void setSources(const QList<CollectionSource> &sources);
    const QList<CollectionSource> &sources() const;
    const CollectionSource *sourceAt(int row) const;
    bool appendSource(const CollectionSource &source);
    bool replaceSource(int row, const CollectionSource &source);
    bool removeSource(int row);
    bool moveSource(int row, int destination);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    QList<CollectionSource> m_sources;
};

#endif // COLLECTIONSOURCEMODEL_H
