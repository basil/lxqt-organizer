#include "contactspane.h"
#include "ui_contactspane.h"

#include "contactmodel.h"
#include "reloadcoordinator.h"
#include "contactsproxymodel.h"
#include "windowcontext.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QTableView>
#include <QToolButton>

ContactsPane::ContactsPane(QWidget *parent)
    : ContactsPane(Deps(), parent)
{}

ContactsPane::ContactsPane(const Deps &deps, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ContactsPane)
    , m_deps(deps)
{
    ui->setupUi(this);
    setupUiBehavior();
    connect(&m_visibility, &CollectionVisibilityFilter::changed, this, [this]() {
        updateContactModel();
        Q_EMIT capabilitiesChanged();
        Q_EMIT itemCountChanged();
    });
    configure(deps);
}

void ContactsPane::configure(const Deps &deps)
{
    if (m_deps.reloads)
    {
        disconnect(m_deps.reloads, nullptr, this, nullptr);
    }
    m_deps = deps;
    if (m_contactModel && m_deps.context)
    {
        m_contactModel->setCollectionSummaryProvider([context = m_deps.context](const QString &collectionId) {
            return context->collectionSummary(CollectionKind::AddressBook, collectionId);
        });
    }
    if (m_deps.reloads)
    {
        connect(m_deps.reloads,
                &ReloadCoordinator::contactsReloaded,
                this,
                &ContactsPane::handleContactsReloaded,
                Qt::UniqueConnection);
    }
}

ContactsPane::~ContactsPane()
{
    delete ui;
}

QString ContactsPane::displayName() const
{
    return tr("Contacts");
}

CollectionKind ContactsPane::collectionKind() const
{
    return CollectionKind::AddressBook;
}

CollectionVisibilityFilter &ContactsPane::visibility()
{
    return m_visibility;
}

bool ContactsPane::can(Capability capability) const
{
    switch (capability)
    {
    case Capability::Find:
    case Capability::FindNext:
    case Capability::FindPrev:
        return true;
    case Capability::Delete:
    case Capability::Edit:
        return selectedContact().storage.isValid();
    }
    return false;
}

void ContactsPane::invoke(Capability capability)
{
    switch (capability)
    {
    case Capability::Find:
        showFindBar();
        return;
    case Capability::FindNext:
        showFindBar();
        findContact(true);
        return;
    case Capability::FindPrev:
        showFindBar();
        findContact(false);
        return;
    case Capability::Edit:
        editSelectedContact();
        return;
    case Capability::Delete:
        deleteSelectedContact();
        return;
    }
}

QString ContactsPane::selectionStatusText() const
{
    bool hasSelection = false;
    const ContactSnapshot contact = selectedContact(&hasSelection);
    const ContactDisplaySnapshot display = CalendarSnapshot::contactDisplaySnapshot(contact);
    if (hasSelection && !display.isEmpty)
    {
        const QString collectionName =
            m_deps.context
                ? m_deps.context->collectionSummary(CollectionKind::AddressBook, contact.storage.collectionId)
                      .displayName
                : contact.storage.collectionId;
        return tr("Address Book: %1").arg(collectionName);
    }
    return tr("%n contact(s)", nullptr, m_visibleItemCount);
}

int ContactsPane::visibleItemCount() const
{
    return m_visibleItemCount;
}

QTableView *ContactsPane::tableViewContacts() const
{
    return ui->tableViewContacts;
}

QWidget *ContactsPane::contactFindBar() const
{
    return ui->widgetContactFindBar;
}

QLineEdit *ContactsPane::contactFindLineEdit() const
{
    return ui->lineEditContactFind;
}

QLabel *ContactsPane::contactFindStatusLabel() const
{
    return ui->labelContactFindStatus;
}

QToolButton *ContactsPane::closeContactFindButton() const
{
    return ui->toolButtonCloseContactFind;
}

QToolButton *ContactsPane::contactFindNextButton() const
{
    return ui->toolButtonContactFindNext;
}

QToolButton *ContactsPane::contactFindPrevButton() const
{
    return ui->toolButtonContactFindPrev;
}

void ContactsPane::setContacts(const QList<ContactSnapshot> &contacts)
{
    m_contacts = contacts;
    updateContactModel();
}

QList<ContactSnapshot> ContactsPane::contacts() const
{
    return m_contacts;
}

ContactSnapshot ContactsPane::selectedContact(bool *hasSelection) const
{
    if (hasSelection)
    {
        *hasSelection = false;
    }
    if (!ui->tableViewContacts || !ui->tableViewContacts->selectionModel() || !m_proxyModelContacts || !m_contactModel)
    {
        return {};
    }

    const QModelIndex index = ui->tableViewContacts->currentIndex();
    if (!index.isValid() || !ui->tableViewContacts->selectionModel()->isSelected(index))
    {
        return {};
    }

    const QModelIndex sourceIndex = m_proxyModelContacts->mapToSource(index);
    if (sourceIndex.isValid() && hasSelection)
    {
        *hasSelection = true;
    }
    return sourceIndex.isValid() ? m_contactModel->getContactSnapshot(sourceIndex.row()) : ContactSnapshot();
}

void ContactsPane::setContactDetailsVisible(bool visible)
{
    m_detailsVisible = visible;
    ui->tableViewContacts->setColumnHidden(1, !visible);
    ui->tableViewContacts->setColumnHidden(4, !visible);
    ui->tableViewContacts->setColumnHidden(5, !visible);
    ui->tableViewContacts->setColumnHidden(7, !visible);
    ui->tableViewContacts->setColumnHidden(8, !visible);
    ui->tableViewContacts->setColumnHidden(9, !visible);
    ui->tableViewContacts->setColumnHidden(11, !visible);
}

bool ContactsPane::contactDetailsVisible() const
{
    return m_detailsVisible;
}

void ContactsPane::showFindBar()
{
    m_findVisible = true;
    ui->widgetContactFindBar->show();
    ui->lineEditContactFind->setFocus(Qt::ShortcutFocusReason);
    ui->lineEditContactFind->selectAll();
}

void ContactsPane::hideFindBar()
{
    m_findVisible = false;
    ui->labelContactFindStatus->clear();
    ui->widgetContactFindBar->hide();
}

bool ContactsPane::findContact(bool forward)
{
    if (!m_findVisible)
    {
        showFindBar();
    }
    const QString needle = ui->lineEditContactFind->text();
    if (needle.isEmpty())
    {
        ui->lineEditContactFind->setFocus(Qt::ShortcutFocusReason);
        return false;
    }

    if (!m_proxyModelContacts || m_proxyModelContacts->rowCount() == 0)
    {
        ui->labelContactFindStatus->setText(tr("No more items"));
        return false;
    }
    const QString needleLower = needle.toLower();
    const int rows = m_proxyModelContacts->rowCount();
    const QModelIndex currentProxy = ui->tableViewContacts->currentIndex();
    int startProxy =
        currentProxy.isValid() ? (forward ? currentProxy.row() + 1 : currentProxy.row() - 1) : (forward ? 0 : rows - 1);

    const int step = forward ? 1 : -1;
    for (int r = startProxy; r >= 0 && r < rows; r += step)
    {
        const QModelIndex proxyIdx = m_proxyModelContacts->index(r, 0);
        const QModelIndex srcIdx = m_proxyModelContacts->mapToSource(proxyIdx);
        if (contactRowMatches(srcIdx.row(), needleLower))
        {
            ui->tableViewContacts->setCurrentIndex(proxyIdx);
            ui->tableViewContacts->scrollTo(proxyIdx, QAbstractItemView::PositionAtCenter);
            ui->labelContactFindStatus->clear();
            return true;
        }
    }
    ui->labelContactFindStatus->setText(tr("No more items"));
    return false;
}

void ContactsPane::setupUiBehavior()
{
    m_contactModel = new ContactModel(this);
    if (m_deps.context)
    {
        m_contactModel->setCollectionSummaryProvider([context = m_deps.context](const QString &collectionId) {
            return context->collectionSummary(CollectionKind::AddressBook, collectionId);
        });
    }
    m_proxyModelContacts = new ContactsProxyModel(this);
    m_proxyModelContacts->setSourceModel(m_contactModel);

    ui->tableViewContacts->horizontalHeader()->setVisible(true);
    ui->tableViewContacts->horizontalHeader()->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    ui->tableViewContacts->horizontalHeader()->setStretchLastSection(false);
    ui->tableViewContacts->horizontalHeader()->setHighlightSections(false);
    ui->tableViewContacts->horizontalHeader()->setSectionsClickable(true);
    ui->tableViewContacts->horizontalHeader()->setSortIndicatorShown(true);
    ui->tableViewContacts->verticalHeader()->setVisible(false);
    ui->tableViewContacts->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 12);
    ui->tableViewContacts->setAlternatingRowColors(true);
    ui->tableViewContacts->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableViewContacts->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableViewContacts->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableViewContacts->setShowGrid(false);
    ui->tableViewContacts->setFrameShape(QFrame::NoFrame);
    ui->tableViewContacts->setSortingEnabled(true);
    ui->tableViewContacts->setModel(m_proxyModelContacts);
    ui->tableViewContacts->setContextMenuPolicy(Qt::CustomContextMenu);

    ui->widgetContactFindBar->hide();
    ui->toolButtonCloseContactFind->setIcon(QIcon::fromTheme(QStringLiteral("window-close")));
    ui->lineEditContactFind->setPlaceholderText(tr("Find"));
    ui->lineEditContactFind->addAction(QIcon::fromTheme(QStringLiteral("edit-find")), QLineEdit::LeadingPosition);
    ui->toolButtonContactFindPrev->setIcon(QIcon::fromTheme(QStringLiteral("go-up")));
    ui->toolButtonContactFindNext->setIcon(QIcon::fromTheme(QStringLiteral("go-down")));
    connect(ui->toolButtonCloseContactFind, &QToolButton::clicked, this, &ContactsPane::hideFindBar);
    connect(ui->toolButtonContactFindNext, &QToolButton::clicked, this, [this]() { findContact(true); });
    connect(ui->toolButtonContactFindPrev, &QToolButton::clicked, this, [this]() { findContact(false); });
    connect(ui->lineEditContactFind, &QLineEdit::returnPressed, this, [this]() { findContact(true); });
    connect(ui->lineEditContactFind, &QLineEdit::textChanged, ui->labelContactFindStatus, &QLabel::clear);
    connect(ui->tableViewContacts, &QTableView::doubleClicked, this, [this](const QModelIndex &) {
        invoke(Capability::Edit);
    });
    connect(ui->tableViewContacts, &QTableView::clicked, this, [this](const QModelIndex &) {
        Q_EMIT selectionChanged();
        Q_EMIT capabilitiesChanged();
    });
    connect(ui->tableViewContacts, &QTableView::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = ui->tableViewContacts->indexAt(pos);
        if (index.isValid())
        {
            ui->tableViewContacts->setCurrentIndex(index);
        }

        QMenu menu(this);
        QAction *newAction = menu.addAction(QIcon::fromTheme(QStringLiteral("contact-new")), tr("New Contact"));
        menu.addSeparator();
        QAction *editAction = menu.addAction(tr("Edit Contact"));
        QAction *mailAction = menu.addAction(QIcon::fromTheme(QStringLiteral("mail-message-new")), tr("Mail To..."));
        menu.addSeparator();
        QAction *deleteAction = menu.addAction(QIcon::fromTheme(QStringLiteral("edit-delete")), tr("Delete Contact"));
        editAction->setEnabled(index.isValid());
        mailAction->setEnabled(index.isValid());
        deleteAction->setEnabled(index.isValid());

        QAction *selectedAction = menu.exec(ui->tableViewContacts->viewport()->mapToGlobal(pos));
        if (selectedAction == newAction)
        {
            newContact();
        }
        else if (selectedAction == editAction && index.isValid())
        {
            invoke(Capability::Edit);
        }
        else if (selectedAction == mailAction && index.isValid())
        {
            mailSelectedContact();
        }
        else if (selectedAction == deleteAction && index.isValid())
        {
            invoke(Capability::Delete);
        }
    });
}

void ContactsPane::updateContactModel()
{
    if (!m_contactModel || !m_proxyModelContacts)
    {
        return;
    }
    m_contactModel->clearAllContacts();
    for (const ContactSnapshot &contact : m_contacts)
    {
        if (m_visibility.isVisible(contact.storage.collectionId))
        {
            m_contactModel->addContactSnapshot(contact);
        }
    }
    m_visibleItemCount = m_contactModel->rowCount();
    m_proxyModelContacts->setSourceModel(m_contactModel);
    ui->tableViewContacts->sortByColumn(2, Qt::AscendingOrder);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    ui->tableViewContacts->horizontalHeader()->setSectionResizeMode(12, QHeaderView::ResizeToContents);
    ui->tableViewContacts->setColumnWidth(0, 140);
    ui->tableViewContacts->setColumnWidth(2, 140);
    ui->tableViewContacts->setColumnWidth(6, 130);
    ui->tableViewContacts->setColumnWidth(10, 130);
    setContactDetailsVisible(m_detailsVisible);
    if (QItemSelectionModel *selectionModel = ui->tableViewContacts->selectionModel())
    {
        connect(selectionModel,
                &QItemSelectionModel::currentChanged,
                this,
                &ContactsPane::emitSelectionAndCapabilitiesChanged,
                Qt::UniqueConnection);
    }
    Q_EMIT itemCountChanged();
    Q_EMIT selectionChanged();
    Q_EMIT capabilitiesChanged();
}

bool ContactsPane::contactRowMatches(int sourceRow, const QString &needleLower) const
{
    if (sourceRow < 0 || !m_contactModel || sourceRow >= m_contactModel->rowCount())
    {
        return false;
    }
    const int cols = m_contactModel->columnCount();
    for (int c = 0; c < cols; ++c)
    {
        const QVariant value = m_contactModel->data(m_contactModel->index(sourceRow, c), Qt::DisplayRole);
        if (value.toString().toLower().contains(needleLower))
        {
            return true;
        }
    }
    return false;
}

void ContactsPane::mailSelectedContact()
{
    bool hasSelection = false;
    const ContactSnapshot contact = selectedContact(&hasSelection);
    Q_EMIT mailContactRequested(hasSelection ? contact : ContactSnapshot());
}

void ContactsPane::newContact()
{
    Q_EMIT newContactRequested();
}

void ContactsPane::editSelectedContact()
{
    bool hasSelection = false;
    const ContactSnapshot contact = selectedContact(&hasSelection);
    Q_EMIT editContactRequested(hasSelection ? contact : ContactSnapshot());
}

void ContactsPane::editContact(const ContactSnapshot &contact)
{
    Q_EMIT editContactRequested(contact);
}

bool ContactsPane::deleteSelectedContact()
{
    bool hasSelection = false;
    const ContactSnapshot contact = selectedContact(&hasSelection);
    Q_EMIT deleteContactRequested(hasSelection ? contact : ContactSnapshot());
    return hasSelection;
}

bool ContactsPane::deleteContactWithPrompt(const ContactSnapshot &contact)
{
    Q_EMIT deleteContactRequested(contact);
    return contact.storage.isValid();
}

void ContactsPane::handleContactsReloaded(const ReloadCoordinator::ContactReloadPayload &payload)
{
    setContacts(payload.contactList);
    if (!payload.readFailures.isEmpty())
    {
        Q_EMIT readFailures(payload.readFailures);
    }
}

void ContactsPane::emitSelectionAndCapabilitiesChanged(const QModelIndex &current)
{
    Q_UNUSED(current)
    Q_EMIT selectionChanged();
    Q_EMIT capabilitiesChanged();
}

void ContactsPane::reloadContacts()
{
    if (m_deps.reloads)
    {
        m_deps.reloads->reloadContacts();
    }
}
