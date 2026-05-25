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

#ifndef DIALOGCONTACT_H
#define DIALOGCONTACT_H

#include "contacteditordata.h"

#include <QDialog>
#include <QDate>
#include <QDebug>
#include <QList>
#include <QMessageBox>
#include <QPair>

namespace Ui {
class DialogContact;
}

class DialogContact : public QDialog
{
    Q_OBJECT

public:
    explicit DialogContact(QWidget *parent = nullptr);
    ~DialogContact();

    ContactEditorData data() const;
    void setData(const ContactEditorData &data);

    QString firstName; //=QLatin1String("");
    QString middleNames;//=QLatin1String("");
    QString lastName; //=QLatin1String("");
    QString email; //=QLatin1String("");
    QDate birthDate;
    int birthDateId=0;

    QString getFirstName();
    QString getMiddleNames();
    QString getLastName();
    QString getEmail();
    QString getCollectionId() const;
    void setCollectionOptions(const QList<QPair<QString, QString>> &collections, int currentIndex);
    QDate getBirthDate();
    int getAddToCalendar();

    //Contact details
    QString street; //=QLatin1String("");
    QString district; //=QLatin1String("");
    QString city; //=QLatin1String("");
    QString county; //=QLatin1String("");
    QString postcode; //=QLatin1String("");
    QString country; //=QLatin1String("");
    QString phoneNumber; //could have + code
    int addToCalendar=0;

    QString getStreet();
    QString getDistrict();
    QString getCity();
    QString getCounty();
    QString getPostcode();
    QString getCountry();
    QString getPhoneNumber();

    //Set externally with setLabelTranslations
    QString t_dialog_title;
    QString t_first_name;
    QString t_mid_name;
    QString t_last_name;
    QString t_email;
    QString t_collection;
    QString t_street;
    QString t_district;
    QString t_city;
    QString t_county;
    QString t_postcode;
    QString t_country;
    QString t_telephone;

    QString t_born_on;
    QString t_birthday_unknown;
    QString t_add_to_calendar;

    void setDialogTitleTranslation(QString translation);
    void setFirstNameTranslation(QString translation);
    void setMidNameTranslation(QString translation);
    void setLastNameTranslation(QString translation);
    void setEmailTranslation(QString translation);
    void setCollectionTranslation(QString translation);
    void setStreetTranslation(QString translation);
    void setDistrictTranslation(QString translation);
    void setCityTranslation(QString translation);
    void setCountyTranslation(QString translation);
    void setPostcodeTranslation(QString translation);
    void setCountryTranslation(QString translation);
    void setTelephoneTranslation(QString translation);

    void setBornOnTranslation(QString translation);
    void setBirthdayUnknownTranslation(QString translation);
    void setAddToCalendarTranslation(QString translation);

    void setLabelTranslations();


private Q_SLOTS:
        void accept();
        void on_checkBoxBirthdayUnknown_stateChanged(int arg1);

        void on_dateEditBirthDate_userDateChanged(const QDate &date);

        void on_checkBoxAddBirthdayToCal_stateChanged(int arg1);

private:
    Ui::DialogContact *ui;
};

#endif // DIALOGCONTACT_H
