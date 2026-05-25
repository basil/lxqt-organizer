/***************************************************************************
 *   Author Alan Crispin aka. crispina                 *
 *   crispinalan@gmail.com                                                    *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>. *
 ***************************************************************************/

#include "contactmodel.h"
#include "collectionuiutils.h"

#include <QLocale>

#include <utility>

namespace {

ContactListRow contactRow(const ContactSnapshot &contact, const CollectionSummary &collection)
{
    return {CalendarSnapshot::contactDisplaySnapshot(contact, collection), contact};
}

QList<ContactListRow> contactRows(const QList<ContactSnapshot> &contacts,
                                  const ContactModel::CollectionSummaryProvider &provider)
{
    QList<ContactListRow> rows;
    rows.reserve(contacts.size());
    for (const ContactSnapshot &contact : contacts) {
        const CollectionSummary collection = provider ? provider(contact.storage.collectionId) : CollectionSummary{contact.storage.collectionId, {}, {}, false};
        rows.append(contactRow(contact, collection));
    }
    return rows;
}

} // namespace

ContactModel::ContactModel(QObject *parent):
   QAbstractTableModel(parent)
{
}

ContactModel::ContactModel(const QList<ContactSnapshot> &contactList, QObject *parent)
    : QAbstractTableModel(parent),
      modelContactList(contactRows(contactList, m_collectionSummaryProvider))
{
}

void ContactModel::setCollectionSummaryProvider(CollectionSummaryProvider provider)
{
    m_collectionSummaryProvider = std::move(provider);
    if (!modelContactList.isEmpty()) {
        Q_EMIT dataChanged(index(0, 0), index(modelContactList.size() - 1, columnCount() - 1));
    }
}

void ContactModel::addContactSnapshot(const ContactSnapshot &contact)
{
    beginInsertRows(QModelIndex(), rowCount(), rowCount());
    modelContactList.append(contactRow(contact, collectionSummary(contact.storage.collectionId)));
    endInsertRows();
}

void ContactModel::setContactSnapshots(const QList<ContactSnapshot> &contacts)
{
    beginResetModel();
    modelContactList = contactRows(contacts, m_collectionSummaryProvider);
    endResetModel();
}

ContactSnapshot ContactModel::getContactSnapshot(int index) const
{
    return modelContactList.value(index).edit;
}

void ContactModel::clearAllContacts()
{
    beginResetModel();
    modelContactList.clear();
    endResetModel();
}

void ContactModel::removeContact(int idx)
{
    if (idx < 0 || idx >= modelContactList.size()) {
        return;
    }
    beginRemoveRows(QModelIndex(), idx, idx);
    modelContactList.removeAt(idx);
    endRemoveRows();
}

CollectionSummary ContactModel::collectionSummary(const QString &collectionId) const
{
    return m_collectionSummaryProvider ? m_collectionSummaryProvider(collectionId)
                                       : CollectionSummary{collectionId, {}, {}, false};
}

int ContactModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent)
    return modelContactList.size();
}

int ContactModel::columnCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return 13; //13 columns (see cases below)
}

QVariant ContactModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) {
        return QVariant();
    }
    if (index.row() >= modelContactList.size() || index.row() < 0) {
        return QVariant();
    }


    if (role == Qt::DisplayRole) {

           const ContactDisplaySnapshot& c = modelContactList.at(index.row()).display;
           const QDate birthdayDate = c.birthday;
           const QString birthdayDateStr = birthdayDate.isValid()
                   ? QLocale().toString(birthdayDate, QLocale::ShortFormat)
                   : QString();


           switch (index.column()) {
           case 0:
               return c.givenName;
           case 1:
               return c.additionalName;
           case 2:
               return c.familyName;
           case 3:
               return c.preferredEmail;
           case 4:
               return c.street;
           case 5:
               return c.district;
           case 6:
               return c.city;
           case 7:
               return c.county;
           case 8:
               return c.postcode;
           case 9:
               return c.country;
           case 10:
               return c.phoneNumber;
           case 11:
               return birthdayDateStr;
           case 12:
               return c.collection.displayName;


           default:
               return QVariant();
           }
       }
       else if (role == Qt::DecorationRole && index.column() == 12) {
           const ContactDisplaySnapshot& c = modelContactList.at(index.row()).display;
           return CollectionUiUtils::colorSwatchDecoration(c.collection.color);
       }
       else if (role == Qt::TextAlignmentRole){
           return static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft);
       }
       return QVariant();
}



QVariant ContactModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();

    if (orientation == Qt::Horizontal) {
        switch (section) {
        case 0:
            return t_first_name;
        case 1:
            return t_mid_name;
        case 2:
            return t_last_name;
        case 3:
            return t_email;
        case 4:
            return t_street;
        case 5:
            return t_district;
        case 6:
            return t_city;
        case 7:
            return t_county;
        case 8:
            return t_postcode;
        case 9:
            return t_country;
        case 10:
            return t_telephone;
        case 11:
            return t_birthday;
        case 12:
            return QStringLiteral("Collection");
        default:
            return QVariant();
        }
    }
    return section + 1;
}

void ContactModel::setFirstNameTranslation(QString translation)
{
    t_first_name=translation;
}

void ContactModel::setMidNameTranslation(QString translation)
{
    t_mid_name=translation;
}

void ContactModel::setLastNameTranslation(QString translation)
{
    t_last_name=translation;
}

void ContactModel::setEmailTranslation(QString translation)
{
    t_email=translation;
}

void ContactModel::setStreetTranslation(QString translation)
{
    t_street=translation;
}

void ContactModel::setDistrictTranslation(QString translation)
{
    t_district=translation;
}

void ContactModel::setCityTranslation(QString translation)
{
    t_city=translation;
}

void ContactModel::setCountyTransaltion(QString translation)
{
    t_county=translation;
}

void ContactModel::setPostcodeTranslation(QString translation)
{
    t_postcode=translation;
}

void ContactModel::setCountryTranslation(QString translation)
{
    t_country=translation;
}

void ContactModel::setTelephoneTranslation(QString translation)
{
    t_telephone=translation;
}

void ContactModel::setBirthdayTranslation(QString translation)
{
    t_birthday=translation;
}
