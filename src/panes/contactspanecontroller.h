#ifndef CONTACTSPANECONTROLLER_H
#define CONTACTSPANECONTROLLER_H

#include "contactspane.h"

#include <QObject>

class ContactDialog;
struct CollectionSelection;

class ContactsPaneController : public QObject
{
    Q_OBJECT

public:
    explicit ContactsPaneController(ContactsPane *pane, const ContactsPane::Deps &deps, QObject *parent = nullptr);

private:
    void newContact();
    void editContact(const ContactSnapshot &contact);
    void deleteContactWithPrompt(const ContactSnapshot &contact);
    void mailContact(const ContactSnapshot &contact);
    CollectionSelection writableCollectionSelection(const QString &currentCollectionId = QString()) const;
    void configureContactDialog(ContactDialog &contactDialog,
                                const QString &title,
                                const CollectionSelection &collectionSelection) const;
    void reloadContacts();

    ContactsPane *m_pane = nullptr;
    ContactsPane::Deps m_deps;
};

#endif // CONTACTSPANECONTROLLER_H
