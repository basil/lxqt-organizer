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

#include "dialogcontact.h"
#include "ui_dialogcontact.h"

#include "contactutils.h"

DialogContact::DialogContact(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::DialogContact)
{
    ui->setupUi(this);
    //New Contact
    //setWindowTitle(QStringLiteral("New Contact"));
    this->birthDate=QDate(); //null

    //setLabelTranslations();


    //ui->checkBoxBirthdayUnknown->setText(QStringLiteral("Birthday Unknown"));
    //ui->checkBoxAddBirthdayToCal->setText(QStringLiteral("Add To Calendar"));
    ui->dateEditBirthDate->setDate(QDate::currentDate());
    ui->checkBoxBirthdayUnknown->setCheckState(Qt::Checked);
    ui->lineEditCollection->hide();
    ui->comboBoxCollection->show();

}

DialogContact::~DialogContact()
{
    delete ui;
}

QString DialogContact::getFirstName()
{
    return data().firstName;
}

QString DialogContact::getMiddleNames()
{
    return data().middleNames;
}

QString DialogContact::getLastName()
{
    return data().lastName;
}

QString DialogContact::getEmail()
{
    return data().email;
}

QString DialogContact::getCollectionId() const
{
    return ui->comboBoxCollection->currentData().toString();
}

void DialogContact::setCollectionOptions(const QList<QPair<QString, QString>> &collections, int currentIndex)
{
    ui->comboBoxCollection->clear();
    for (const QPair<QString, QString> &collection : collections) {
        ui->comboBoxCollection->addItem(collection.first, collection.second);
    }
    if (currentIndex >= 0 && currentIndex < ui->comboBoxCollection->count()) {
        ui->comboBoxCollection->setCurrentIndex(currentIndex);
    }
    ui->comboBoxCollection->setEnabled(ui->comboBoxCollection->count() > 1);
    ui->labelCollection->setVisible(!collections.isEmpty());
    ui->labelCollection->setBuddy(ui->comboBoxCollection);
    ui->comboBoxCollection->setVisible(!collections.isEmpty());
    ui->lineEditCollection->hide();
}

QDate DialogContact::getBirthDate()
{
    return data().birthDate;
}

int DialogContact::getAddToCalendar()
{
    return data().addToCalendar;
}

QString DialogContact::getStreet()
{
    return data().street;
}

QString DialogContact::getDistrict()
{
    return data().district;
}

QString DialogContact::getCity()
{
    return data().city;
}

QString DialogContact::getCounty()
{
    return data().county;
}

QString DialogContact::getPostcode()
{
    return data().postcode;

}

QString DialogContact::getCountry()
{
    return data().country;
}

QString DialogContact::getPhoneNumber()
{
    return data().phoneNumber;
}

ContactEditorData DialogContact::data() const
{
    ContactEditorData value;
    value.firstName = ui->lineEditFirstName->text().trimmed();
    value.middleNames = ui->lineEditMiddleNames->text().trimmed();
    value.lastName = ui->lineEditLastName->text().trimmed();
    value.email = ui->lineEditEmail->text().trimmed();
    value.street = ui->lineEditStreet->text().trimmed();
    value.district = ui->lineEditDistrict->text().trimmed();
    value.city = ui->lineEditCity->text().trimmed();
    value.county = ui->lineEditCounty->text().trimmed();
    value.postcode = ui->lineEditPostcode->text().trimmed();
    value.country = ui->lineEditCountry->text().trimmed();
    value.phoneNumber = ui->lineEditTelephone->text().trimmed();
    value.birthDate = ui->checkBoxBirthdayUnknown->isChecked() ? QDate() : ui->dateEditBirthDate->date();
    value.addToCalendar = ui->checkBoxAddBirthdayToCal->isChecked() && value.birthDate.isValid() ? 1 : 0;
    value.collectionId = ui->comboBoxCollection->currentData().toString();
    return value;
}

void DialogContact::setData(const ContactEditorData &data)
{
    ui->lineEditFirstName->setText(data.firstName);
    ui->lineEditMiddleNames->setText(data.middleNames);
    ui->lineEditLastName->setText(data.lastName);
    ui->lineEditEmail->setText(data.email);
    ui->lineEditStreet->setText(data.street);
    ui->lineEditDistrict->setText(data.district);
    ui->lineEditCity->setText(data.city);
    ui->lineEditCounty->setText(data.county);
    ui->lineEditPostcode->setText(data.postcode);
    ui->lineEditCountry->setText(data.country);
    ui->lineEditTelephone->setText(data.phoneNumber);
    if (data.birthDate.isValid()) {
        ui->checkBoxBirthdayUnknown->setChecked(false);
        ui->dateEditBirthDate->setDate(data.birthDate);
        ui->dateEditBirthDate->setEnabled(true);
        ui->checkBoxAddBirthdayToCal->setEnabled(true);
        ui->labelBornOn->setEnabled(true);
    } else {
        ui->checkBoxBirthdayUnknown->setChecked(true);
        ui->dateEditBirthDate->clear();
        ui->dateEditBirthDate->setEnabled(false);
        ui->checkBoxAddBirthdayToCal->setEnabled(false);
        ui->labelBornOn->setEnabled(false);
    }
    ui->checkBoxAddBirthdayToCal->setChecked(data.addToCalendar == 1 && data.birthDate.isValid());
    const int collectionIndex = ui->comboBoxCollection->findData(data.collectionId);
    if (collectionIndex >= 0) {
        ui->comboBoxCollection->setCurrentIndex(collectionIndex);
    }
}

void DialogContact::setDialogTitleTranslation(QString translation)
{
    t_dialog_title=translation;
}

void DialogContact::setFirstNameTranslation(QString translation)
{
    t_first_name=translation;
}

void DialogContact::setMidNameTranslation(QString translation)
{
    t_mid_name=translation;
}

void DialogContact::setLastNameTranslation(QString translation)
{
    t_last_name=translation;
}

void DialogContact::setEmailTranslation(QString translation)
{
    t_email=translation;
}

void DialogContact::setCollectionTranslation(QString translation)
{
    t_collection=translation;
}

void DialogContact::setStreetTranslation(QString translation)
{
    t_street=translation;
}

void DialogContact::setDistrictTranslation(QString translation)
{
    t_district=translation;
}

void DialogContact::setCityTranslation(QString translation)
{
    t_city=translation;
}

void DialogContact::setCountyTranslation(QString translation)
{
    t_county=translation;
}

void DialogContact::setPostcodeTranslation(QString translation)
{
    t_postcode=translation;
}

void DialogContact::setCountryTranslation(QString translation)
{
    t_country=translation;
}

void DialogContact::setTelephoneTranslation(QString translation)
{
    t_telephone=translation;
}

void DialogContact::setBornOnTranslation(QString translation)
{
    t_born_on=translation;
}

void DialogContact::setBirthdayUnknownTranslation(QString translation)
{
    t_birthday_unknown=translation;
}

void DialogContact::setAddToCalendarTranslation(QString translation)
{
    t_add_to_calendar=translation;
}

void DialogContact::setLabelTranslations()
{
    setWindowTitle(t_dialog_title);
    ui->labelFirstName->setText(t_first_name);
    ui->labelMidNames->setText(t_mid_name);
    ui->labelLastName->setText(t_last_name);
    ui->labelEmail->setText(t_email);
    ui->labelCollection->setText(t_collection);
    ui->labelStreet->setText(t_street);
    ui->labelDistrict->setText(t_district);
    ui->labelCity->setText(t_city);
    ui->labelCounty->setText(t_county);
    ui->labelPostcode->setText(t_postcode);
    ui->labelCountry->setText(t_country);
    ui->labelPhone->setText(t_telephone);

    ui->checkBoxBirthdayUnknown->setText(t_birthday_unknown);
    ui->labelBornOn->setText(t_born_on);
    ui->checkBoxAddBirthdayToCal->setText(t_add_to_calendar);
}

void DialogContact::accept()
{
    const ContactEditorData value = data();
    if (value.firstName.isEmpty() || value.lastName.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("Empty Details"),
                                 QStringLiteral("Must enter first and last name"));
        return;
    }
    else {
        //qDebug()<<"Success both fields completed by user";
        QDialog::accept();
    }
}

void DialogContact::on_checkBoxBirthdayUnknown_stateChanged(int arg1)
{
    if (arg1==Qt::Unchecked)
    {
        ui->dateEditBirthDate->setEnabled(true);
        ui->checkBoxAddBirthdayToCal->setEnabled(true);
        ui->labelBornOn->setEnabled(true);
        ui->dateEditBirthDate->setDate(QDate::currentDate());
        birthDate=QDate::currentDate();
    }
    else if (arg1==Qt::Checked) {
        ui->dateEditBirthDate->clear();
        ui->dateEditBirthDate->setEnabled(false);
        ui->checkBoxAddBirthdayToCal->setEnabled(false);
        ui->labelBornOn->setEnabled(false);
        this->birthDate=QDate(); //null
        addToCalendar=0;
    }

}

void DialogContact::on_dateEditBirthDate_userDateChanged(const QDate &date)
{
    this->birthDate=date;
}

void DialogContact::on_checkBoxAddBirthdayToCal_stateChanged(int arg1)
{
    if (arg1==Qt::Unchecked)
    {
        addToCalendar=0;
    }
    else if (arg1==Qt::Checked) {
        addToCalendar=1;
    }
}
