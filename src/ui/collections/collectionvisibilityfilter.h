#ifndef COLLECTIONVISIBILITYFILTER_H
#define COLLECTIONVISIBILITYFILTER_H

#include <QObject>
#include <QSet>
#include <QString>

class CollectionVisibilityFilter : public QObject
{
    Q_OBJECT

public:
    explicit CollectionVisibilityFilter(QObject *parent = nullptr);

    bool isVisible(const QString &collectionId) const;
    bool isHidden(const QString &collectionId) const;
    QSet<QString> hiddenCollectionIds() const;
    void setHiddenCollectionIds(const QSet<QString> &collectionIds);
    void setHidden(const QString &collectionId, bool hidden);

Q_SIGNALS:
    void changed();

private:
    QSet<QString> m_hiddenCollectionIds;
};

#endif // COLLECTIONVISIBILITYFILTER_H
