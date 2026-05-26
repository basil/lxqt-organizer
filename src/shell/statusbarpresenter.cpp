#include "statusbarpresenter.h"

#include "collectiontypes.h"
#include "storageerrormessages.h"
#include "iactivepane.h"

#include <QDate>
#include <QLabel>
#include <QLocale>
#include <QStatusBar>

namespace {

bool sameReadFailure(const ReadFailure &first, const ReadFailure &second)
{
    return first.storage.collectionId == second.storage.collectionId && first.storage.href == second.storage.href &&
           first.status == second.status;
}

QList<ReadFailure> uniqueFailures(const QList<ReadFailure> &readFailures)
{
    QList<ReadFailure> failures;
    for (const ReadFailure &failure : readFailures)
    {
        if (!failure.isFailure())
        {
            continue;
        }
        bool found = false;
        for (const ReadFailure &existing : std::as_const(failures))
        {
            if (sameReadFailure(existing, failure))
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            failures.append(failure);
        }
    }
    return failures;
}

} // namespace

StatusBarPresenter::StatusBarPresenter(QStatusBar *statusBar, QLabel *itemCountLabel, QObject *parent)
    : QObject(parent)
    , m_statusBar(statusBar)
    , m_itemCountLabel(itemCountLabel ? itemCountLabel : new QLabel(statusBar))
    , m_selectedDateLabel(new QLabel(statusBar))
{
    if (m_statusBar)
    {
        m_statusBar->addWidget(m_itemCountLabel, 1);
        m_statusBar->addPermanentWidget(m_selectedDateLabel);
    }
}

void StatusBarPresenter::setLocaleProvider(std::function<QLocale()> localeProvider)
{
    m_localeProvider = std::move(localeProvider);
}

void StatusBarPresenter::setActivePane(IActivePane *pane)
{
    if (m_activePaneObject)
    {
        disconnect(m_activePaneObject, nullptr, this, nullptr);
    }
    m_activePane = pane;
    m_activePaneObject = dynamic_cast<QObject *>(pane);
    if (m_activePaneObject)
    {
        connect(m_activePaneObject, SIGNAL(selectionChanged()), this, SLOT(refresh()));
        connect(m_activePaneObject, SIGNAL(itemCountChanged()), this, SLOT(refresh()));
        connect(m_activePaneObject,
                SIGNAL(readFailures(QList<ReadFailure>)),
                this,
                SLOT(showReadFailures(QList<ReadFailure>)));
        if (m_activePane && m_activePane->collectionKind() == CollectionKind::Calendar)
        {
            connect(m_activePaneObject, SIGNAL(selectedDateChanged(QDate)), this, SLOT(setSelectedDate(QDate)));
        }
    }
    refresh();
}

void StatusBarPresenter::setSelectedDate(const QDate &date, const QLocale &locale)
{
    if (m_selectedDateLabel)
    {
        m_selectedDateLabel->setText(locale.toString(date, QLocale::LongFormat));
    }
}

void StatusBarPresenter::setSelectedDate(const QDate &date)
{
    setSelectedDate(date, m_localeProvider ? m_localeProvider() : QLocale::system());
}

void StatusBarPresenter::showReadFailures(const QList<ReadFailure> &readFailures)
{
    const QList<ReadFailure> failures = uniqueFailures(readFailures);
    if (failures.isEmpty() || !m_statusBar)
    {
        return;
    }
    const QString detail = StorageErrorMessages::storageFailureDetail(failures.first().status);
    const QString message =
        detail.isEmpty() ? tr("%n item(s) could not be loaded.", nullptr, failures.size())
                         : tr("%n item(s) could not be loaded. First error: %1", nullptr, failures.size()).arg(detail);
    m_statusBar->showMessage(message, 10000);
}

void StatusBarPresenter::refresh()
{
    if (!m_itemCountLabel)
    {
        return;
    }
    m_itemCountLabel->setText(m_activePane ? m_activePane->selectionStatusText() : QString());
}
