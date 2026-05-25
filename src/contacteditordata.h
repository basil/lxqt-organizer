#ifndef CONTACTEDITORDATA_H
#define CONTACTEDITORDATA_H

#include <QDate>
#include <QString>

struct ContactFields
{
    QString firstName;
    QString middleNames;
    QString lastName;
    QString email;
    QString street;
    QString district;
    QString city;
    QString county;
    QString postcode;
    QString country;
    QString phoneNumber;
    QDate birthDate;
    int addToCalendar = 0;
    QString collectionId;
};

using ContactEditorData = ContactFields;

#endif // CONTACTEDITORDATA_H
