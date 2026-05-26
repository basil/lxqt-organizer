#ifndef CONTACTSPANE_H
#define CONTACTSPANE_H

#include "iactivepane.h"
#include "collectionvisibilityfilter.h"
#include "contactsnapshot.h"
#include "reloadcoordinator.h"
#include "storageresult.h"

#include <QWidget>

namespace Ui {
class ContactsPane;
}

class QLabel;
class QLineEdit;
class QTableView;
class QToolButton;
class ContactModel;
class ContactService;
class CollectionService;
class PreferencesController;
class ContactsProxyModel;
class WindowContext;
struct CollectionSelection;

class ContactsPane : public QWidget, public IActivePane
{
    Q_OBJECT

public:
    struct Deps
    {
        // All pointers are non-owning. ApplicationContext owns the
        // services for the window lifetime; MainWindow owns reload and
        // preferences coordinators; pane models are QObject-owned by this pane
        // and used on the GUI thread. Null is accepted during default
        // construction and makes service-backed commands no-op until configure().
        const ContactService *contactService = nullptr;
        const CollectionService *collectionService = nullptr;
        ReloadCoordinator *reloads = nullptr;
        PreferencesController *preferences = nullptr;
        WindowContext *context = nullptr;
    };

    explicit ContactsPane(QWidget *parent = nullptr);
    explicit ContactsPane(const Deps &deps, QWidget *parent = nullptr);
    ~ContactsPane() override;

    void configure(const Deps &deps);

    QString displayName() const override;
    CollectionKind collectionKind() const override;
    CollectionVisibilityFilter &visibility();
    bool can(Capability capability) const override;
    void invoke(Capability capability) override;
    QString selectionStatusText() const override;
    int visibleItemCount() const override;

    QTableView *tableViewContacts() const;
    QWidget *contactFindBar() const;
    QLineEdit *contactFindLineEdit() const;
    QLabel *contactFindStatusLabel() const;
    QToolButton *closeContactFindButton() const;
    QToolButton *contactFindNextButton() const;
    QToolButton *contactFindPrevButton() const;

    void setContacts(const QList<ContactSnapshot> &contacts);
    QList<ContactSnapshot> contacts() const;
    ContactSnapshot selectedContact(bool *hasSelection = nullptr) const;
    void setContactDetailsVisible(bool visible);
    bool contactDetailsVisible() const;
    void showFindBar();
    void hideFindBar();
    bool findContact(bool forward);
    void mailSelectedContact();
    void newContact();
    void editSelectedContact();
    void editContact(const ContactSnapshot &contact);
    bool deleteSelectedContact();
    bool deleteContactWithPrompt(const ContactSnapshot &contact);

Q_SIGNALS:
    void capabilitiesChanged();
    void selectionChanged();
    void itemCountChanged();
    void readFailures(const QList<ReadFailure> &failures);
    void newContactRequested();
    void editContactRequested(const ContactSnapshot &contact);
    void deleteContactRequested(const ContactSnapshot &contact);
    void mailContactRequested(const ContactSnapshot &contact);

private:
    void setupUiBehavior();
    void handleContactsReloaded(const ReloadCoordinator::ContactReloadPayload &payload);
    void emitSelectionAndCapabilitiesChanged(const QModelIndex &current);
    void updateContactModel();
    bool contactRowMatches(int sourceRow, const QString &needleLower) const;
    void reloadContacts();

    Ui::ContactsPane *ui = nullptr;
    Deps m_deps;
    CollectionVisibilityFilter m_visibility;
    ContactModel *m_contactModel = nullptr;
    ContactsProxyModel *m_proxyModelContacts = nullptr;
    QList<ContactSnapshot> m_contacts;
    int m_visibleItemCount = 0;
    bool m_detailsVisible = false;
    bool m_findVisible = false;
};

#endif // CONTACTSPANE_H
