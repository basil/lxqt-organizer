#include "collectionvisibilityfilter.h"

CollectionVisibilityFilter::CollectionVisibilityFilter(QObject *parent)
    : QObject(parent)
{}

bool CollectionVisibilityFilter::isVisible(const QString &collectionId) const
{
    return !m_hiddenCollectionIds.contains(collectionId);
}

bool CollectionVisibilityFilter::isHidden(const QString &collectionId) const
{
    return m_hiddenCollectionIds.contains(collectionId);
}

QSet<QString> CollectionVisibilityFilter::hiddenCollectionIds() const
{
    return m_hiddenCollectionIds;
}

void CollectionVisibilityFilter::setHiddenCollectionIds(const QSet<QString> &collectionIds)
{
    if (m_hiddenCollectionIds == collectionIds)
    {
        return;
    }
    m_hiddenCollectionIds = collectionIds;
    Q_EMIT changed();
}

void CollectionVisibilityFilter::setHidden(const QString &collectionId, bool hidden)
{
    if (collectionId.isEmpty())
    {
        return;
    }

    const bool alreadyHidden = m_hiddenCollectionIds.contains(collectionId);
    if (hidden == alreadyHidden)
    {
        return;
    }
    if (hidden)
    {
        m_hiddenCollectionIds.insert(collectionId);
    }
    else
    {
        m_hiddenCollectionIds.remove(collectionId);
    }
    Q_EMIT changed();
}
