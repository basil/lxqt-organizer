#include "contactspanecontroller.h"

#include "collectioncatalog.h"
#include "collectionpicker.h"
#include "collectionservice.h"
#include "contacteditormapper.h"
#include "contactservice.h"
#include "reloadcoordinator.h"
#include "contactdialog.h"
#include "futurewatcher.h"
#include "storageerrormessages.h"

#include <QDesktopServices>
#include <QMessageBox>
#include <QUrl>
#include <QUrlQuery>

namespace {

bool operationSucceeded(StorageStatus status)
{
    return status == StorageStatus::Ok;
}

} // namespace

ContactsPaneController::ContactsPaneController(ContactsPane *pane, const ContactsPane::Deps &deps, QObject *parent)
    : QObject(parent)
    , m_pane(pane)
    , m_deps(deps)
{
    if (!m_pane)
    {
        return;
    }
    connect(m_pane, &ContactsPane::newContactRequested, this, &ContactsPaneController::newContact);
    connect(m_pane, &ContactsPane::editContactRequested, this, &ContactsPaneController::editContact);
    connect(m_pane, &ContactsPane::deleteContactRequested, this, &ContactsPaneController::deleteContactWithPrompt);
    connect(m_pane, &ContactsPane::mailContactRequested, this, &ContactsPaneController::mailContact);
}

void ContactsPaneController::newContact()
{
    if (!m_pane || !m_deps.contactService || !m_deps.collectionService)
    {
        return;
    }

    const CollectionSelection collectionSelection = writableCollectionSelection();
    if (collectionSelection.options.isEmpty())
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("No writable address book collection is available."));
        return;
    }

    ContactDialog contactDialog(m_pane);
    configureContactDialog(contactDialog, tr("New Contact"), collectionSelection);

    if (contactDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const ContactEditorData contactData = contactDialog.data();
    ContactSnapshot item = ContactEditorMapper::contactFromEditorData(contactData);
    const QString collectionId = contactData.collectionId;
    FutureWatcher::watch(m_pane,
                               m_deps.contactService->addContactAsync(item, collectionId),
                               [this](const ContactService::ContactSaveResult &saveResult) {
                                   if (!saveResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("contact"), saveResult.status));
                                       return;
                                   }
                                   reloadContacts();
                               });
}

void ContactsPaneController::editContact(const ContactSnapshot &contact)
{
    if (!m_pane || !m_deps.contactService || !m_deps.collectionService)
    {
        return;
    }
    if (!contact.storage.isValid())
    {
        QMessageBox::information(m_pane, tr("Organizer"), tr("Select a contact to edit."));
        return;
    }

    ContactSnapshot currentContact = contact;
    if (CalendarSnapshot::contactDisplaySnapshot(currentContact).isEmpty)
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load contact."));
        reloadContacts();
        return;
    }
    if (!m_deps.collectionService->isAddressBookWritable(currentContact.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This contact belongs to a read-only or unavailable collection."));
        reloadContacts();
        return;
    }

    const CollectionSelection collectionSelection = writableCollectionSelection(currentContact.storage.collectionId);
    ContactEditorData initialData = ContactEditorMapper::fromContact(currentContact);
    initialData.collectionId = currentContact.storage.collectionId;

    ContactDialog contactDialog(m_pane);
    configureContactDialog(contactDialog, tr("Edit Contact"), collectionSelection);
    contactDialog.setData(initialData);

    if (contactDialog.exec() != QDialog::Accepted)
    {
        return;
    }

    const ContactEditorData contactData = contactDialog.data();
    currentContact = ContactEditorMapper::applyToContact(currentContact, contactData);
    const QString destinationCollectionId =
        contactData.collectionId.isEmpty() ? currentContact.storage.collectionId : contactData.collectionId;
    const bool moving = destinationCollectionId != currentContact.storage.collectionId;
    if (moving && !m_deps.collectionService->isAddressBookWritable(destinationCollectionId))
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("The selected address book collection is not writable."));
        reloadContacts();
        return;
    }

    if (moving)
    {
        FutureWatcher::watch(
            m_pane,
            m_deps.contactService->moveContactAsync(currentContact, destinationCollectionId),
            [this](const ContactService::ContactMoveResult &moveResult) {
                if (!moveResult.succeededAndCleanedUp())
                {
                    QMessageBox::warning(m_pane,
                                         tr("Organizer"),
                                         StorageErrorMessages::moveFailureMessage(tr("contact"), moveResult.move));
                    reloadContacts();
                    return;
                }
                reloadContacts();
            });
        return;
    }

    FutureWatcher::watch(m_pane,
                               m_deps.contactService->updateContactAsync(currentContact),
                               [this](const ContactService::ContactSaveResult &updateResult) {
                                   if (!updateResult.isOk())
                                   {
                                       QMessageBox::warning(m_pane,
                                                            tr("Organizer"),
                                                            StorageErrorMessages::operationFailureMessage(
                                                                tr("save"), tr("contact"), updateResult.status));
                                       reloadContacts();
                                       return;
                                   }
                                   reloadContacts();
                               });
}

void ContactsPaneController::deleteContactWithPrompt(const ContactSnapshot &contact)
{
    if (!m_pane || !m_deps.contactService || !m_deps.collectionService)
    {
        return;
    }
    if (!contact.storage.isValid())
    {
        QMessageBox::information(m_pane, tr("Organizer"), tr("Select a contact to delete."));
        return;
    }

    const ContactDisplaySnapshot display = CalendarSnapshot::contactDisplaySnapshot(contact);
    if (display.isEmpty)
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not load contact."));
        reloadContacts();
        return;
    }
    if (!m_deps.collectionService->isAddressBookWritable(contact.storage.collectionId))
    {
        QMessageBox::warning(
            m_pane, tr("Organizer"), tr("This contact belongs to a read-only or unavailable collection."));
        reloadContacts();
        return;
    }

    QString name = QStringLiteral("%1 %2").arg(display.givenName, display.familyName).simplified();
    if (name.isEmpty())
    {
        name = display.preferredEmail;
    }
    if (name.isEmpty())
    {
        name = tr("selected contact");
    }
    const int answer = QMessageBox::warning(m_pane,
                                            tr("Organizer"),
                                            tr("Delete contact \"%1\"?").arg(name),
                                            QMessageBox::Yes | QMessageBox::No,
                                            QMessageBox::No);
    if (answer != QMessageBox::Yes)
    {
        return;
    }

    FutureWatcher::watch(
        m_pane, m_deps.contactService->removeContactAsync(contact), [this](StorageStatus deleteStatus) {
            if (!operationSucceeded(deleteStatus))
            {
                QMessageBox::warning(
                    m_pane,
                    tr("Organizer"),
                    StorageErrorMessages::operationFailureMessage(tr("delete"), tr("contact"), deleteStatus));
                reloadContacts();
                return;
            }
            reloadContacts();
        });
}

void ContactsPaneController::mailContact(const ContactSnapshot &contact)
{
    if (!m_pane || !contact.storage.isValid())
    {
        QMessageBox::information(m_pane, tr("Organizer"), tr("Select a contact to email."));
        return;
    }

    const QString email = CalendarSnapshot::contactDisplaySnapshot(contact).preferredEmail.trimmed();
    if (email.isEmpty())
    {
        QMessageBox::information(m_pane, tr("Organizer"), tr("The selected contact does not have an email address."));
        return;
    }

    QUrl url;
    url.setScheme(QStringLiteral("mailto"));
    url.setPath(email);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("subject"), tr("Enter the subject"));
    query.addQueryItem(QStringLiteral("body"), tr("Enter message"));
    url.setQuery(query);

    if (!QDesktopServices::openUrl(url))
    {
        QMessageBox::warning(m_pane, tr("Organizer"), tr("Could not open the default mail application."));
    }
}

CollectionSelection ContactsPaneController::writableCollectionSelection(const QString &currentCollectionId) const
{
    if (!m_deps.collectionService)
    {
        return {};
    }

    const std::shared_ptr<const CollectionCatalog> catalog = m_deps.collectionService->catalogSnapshot();
    if (!catalog)
    {
        return {};
    }

    return CollectionPicker::writableCollectionSelection(*catalog, CollectionKind::AddressBook, currentCollectionId);
}

void ContactsPaneController::configureContactDialog(ContactDialog &contactDialog,
                                                    const QString &title,
                                                    const CollectionSelection &collectionSelection) const
{
    contactDialog.setWindowTitle(title);
    contactDialog.setCollectionOptions(collectionSelection.options, collectionSelection.currentIndex);
    contactDialog.setModal(true);
}

void ContactsPaneController::reloadContacts()
{
    if (m_deps.reloads)
    {
        m_deps.reloads->reloadContacts();
    }
}
