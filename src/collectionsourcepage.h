#ifndef COLLECTIONSOURCEPAGE_H
#define COLLECTIONSOURCEPAGE_H

#include "collectiontypes.h"

#include <QList>
#include <QString>
#include <QWidget>

class CollectionSourceModel;

namespace Ui {
class CollectionSourcePage;
}

class CollectionSourcePage : public QWidget
{
    Q_OBJECT

public:
    struct DefaultItem
    {
        QString text;
        QString key;
        bool enabled = true;
    };

    explicit CollectionSourcePage(CollectionKind kind,
                                  const QList<CollectionSource> &sources,
                                  QWidget *parent = nullptr);
    ~CollectionSourcePage() override;

    const QList<CollectionSource> &sources() const;
    void setSources(const QList<CollectionSource> &sources);
    bool selectedSource(CollectionSource *source) const;
    bool appendSource(const CollectionSource &source);
    bool replaceSelectedSource(const CollectionSource &source);
    bool removeSelectedSource();
    bool moveSelectedSource(int delta);
    QString defaultKey() const;
    void setDefaultItems(const QList<DefaultItem> &items, const QString &currentKey);
    void selectDefaultKey(const QString &key);

Q_SIGNALS:
    void addSourceRequested();
    void editSourceRequested();
    void removeSourceRequested();
    void moveSourceRequested(int delta);
    void defaultChanged();

private:
    int selectedRow() const;
    void selectRow(int row);
    void setDefaultIndexForKey(const QString &key);
    void setupSourceView();
    void setupActions();
    void connectSignals();
    void showSourceContextMenu(const QPoint &pos);
    void updateActions();

    Ui::CollectionSourcePage *ui = nullptr;
    CollectionKind m_kind = CollectionKind::Calendar;
    CollectionSourceModel *m_sourceModel = nullptr;
};

#endif // COLLECTIONSOURCEPAGE_H
