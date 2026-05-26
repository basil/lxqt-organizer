#ifndef STATUSBARPRESENTER_H
#define STATUSBARPRESENTER_H

#include "storageresult.h"

#include <QObject>
#include <QPointer>
#include <functional>

class QDate;
class IActivePane;
class QLabel;
class QLocale;
class QStatusBar;

class StatusBarPresenter : public QObject
{
    Q_OBJECT

public:
    explicit StatusBarPresenter(QStatusBar *statusBar, QLabel *itemCountLabel = nullptr, QObject *parent = nullptr);

    void setLocaleProvider(std::function<QLocale()> localeProvider);
    void setActivePane(IActivePane *pane);
    void setSelectedDate(const QDate &date, const QLocale &locale);

public Q_SLOTS:
    void setSelectedDate(const QDate &date);
    void showReadFailures(const QList<ReadFailure> &readFailures);
    void refresh();

private:
    QStatusBar *m_statusBar = nullptr;
    QLabel *m_itemCountLabel = nullptr;
    QLabel *m_selectedDateLabel = nullptr;
    IActivePane *m_activePane = nullptr;
    QPointer<QObject> m_activePaneObject;
    std::function<QLocale()> m_localeProvider;
};

#endif // STATUSBARPRESENTER_H
