#include "actionrouter.h"

#include "calendarpane.h"
#include "contactspane.h"
#include "ui_mainwindow.h"

ActionRouter::ActionRouter(Ui::MainWindow *ui, QObject *parent)
    : QObject(parent)
    , m_ui(ui)
{
    if (!m_ui)
    {
        return;
    }
    connect(m_ui->actionDelete, &QAction::triggered, this, [this]() { dispatch(IActivePane::Capability::Delete); });
    connect(m_ui->actionNew_Event, &QAction::triggered, this, [this]() {
        if (m_calendarPane)
        {
            m_calendarPane->newEvent();
        }
    });
    connect(m_ui->actionNew_Task, &QAction::triggered, this, [this]() {
        if (m_calendarPane)
        {
            m_calendarPane->newTask();
        }
    });
    connect(m_ui->actionNew_Contact, &QAction::triggered, this, [this]() {
        if (m_contactsPane)
        {
            m_contactsPane->newContact();
        }
    });
    connect(m_ui->actionMail_To, &QAction::triggered, this, [this]() {
        if (m_contactsPane)
        {
            m_contactsPane->mailSelectedContact();
        }
    });
    connect(m_ui->actionFind, &QAction::triggered, this, [this]() { dispatch(IActivePane::Capability::Find); });
    connect(
        m_ui->actionFind_Next, &QAction::triggered, this, [this]() { dispatch(IActivePane::Capability::FindNext); });
    connect(m_ui->actionFind_Previous, &QAction::triggered, this, [this]() {
        dispatch(IActivePane::Capability::FindPrev);
    });
}

void ActionRouter::setActivePane(IActivePane *pane)
{
    if (m_activePaneObject)
    {
        disconnect(m_activePaneObject, nullptr, this, nullptr);
    }
    m_activePane = pane;
    m_activePaneObject = dynamic_cast<QObject *>(pane);
    if (m_activePaneObject)
    {
        connect(m_activePaneObject, SIGNAL(capabilitiesChanged()), this, SLOT(refreshActionState()));
        connect(m_activePaneObject, SIGNAL(selectionChanged()), this, SLOT(refreshActionState()));
    }
    refreshActionState();
}

void ActionRouter::setCommandPanes(CalendarPane *calendarPane, ContactsPane *contactsPane)
{
    m_calendarPane = calendarPane;
    m_contactsPane = contactsPane;
}

void ActionRouter::refreshActionState()
{
    if (!m_ui)
    {
        return;
    }
    auto setEnabled = [this](QAction *action, IActivePane::Capability capability) {
        if (action)
        {
            action->setEnabled(m_activePane && m_activePane->can(capability));
        }
    };
    setEnabled(m_ui->actionDelete, IActivePane::Capability::Delete);
    setEnabled(m_ui->actionFind, IActivePane::Capability::Find);
    setEnabled(m_ui->actionFind_Next, IActivePane::Capability::FindNext);
    setEnabled(m_ui->actionFind_Previous, IActivePane::Capability::FindPrev);
}

void ActionRouter::dispatch(IActivePane::Capability capability)
{
    if (m_activePane && m_activePane->can(capability))
    {
        m_activePane->invoke(capability);
    }
}
