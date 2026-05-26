#ifndef ACTIONROUTER_H
#define ACTIONROUTER_H

#include "iactivepane.h"

#include <QObject>
#include <QPointer>

namespace Ui {
class MainWindow;
}

class CalendarPane;
class ContactsPane;

class ActionRouter : public QObject
{
    Q_OBJECT

public:
    ActionRouter(Ui::MainWindow *ui, QObject *parent = nullptr);

    void setActivePane(IActivePane *pane);
    void setCommandPanes(CalendarPane *calendarPane, ContactsPane *contactsPane);

public Q_SLOTS:
    void refreshActionState();

private:
    void dispatch(IActivePane::Capability capability);

    Ui::MainWindow *m_ui = nullptr;
    IActivePane *m_activePane = nullptr;
    QPointer<QObject> m_activePaneObject;
    CalendarPane *m_calendarPane = nullptr;
    ContactsPane *m_contactsPane = nullptr;
};

#endif // ACTIONROUTER_H
