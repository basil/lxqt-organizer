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

#include "dialogupcomingbirthdays.h"
#include "ui_dialogupcomingbirthdays.h"

#include "printoutput.h"

#include <QIcon>

DialogUpcomingBirthdays::DialogUpcomingBirthdays(QWidget *parent,
                                                 QList<ContactSnapshot> *contactList):
    QDialog(parent),
    ui(new Ui::DialogUpcomingBirthdays)
{
    ui->setupUi(this);
    setWindowTitle(t_title);
    if (contactList) {
        dialogContactList=*contactList;
    }

    birthdayList = ReportBuilder::upcomingBirthdayRows(dialogContactList, QDate::currentDate(), QLocale::system());
    birthdayListModel = new BirthdayListModel(birthdayList, this);
    ui->listViewBirthdays->setModel(birthdayListModel);
    ui->pushButtonPrint->setIcon(QIcon::fromTheme(QStringLiteral("document-print")));
    ui->pushButtonPrint->setText(tr("Print..."));
    ui->pushButtonPrint->setEnabled(!birthdayList.isEmpty());
    ui->pushButtonExportPdf->setIcon(QIcon::fromTheme(QStringLiteral("document-save-as")));
    ui->pushButtonExportPdf->setEnabled(!birthdayList.isEmpty());
    ui->pushButtonPrintPreview->setIcon(QIcon::fromTheme(QStringLiteral("document-print-preview")));
    ui->pushButtonPrintPreview->setEnabled(!birthdayList.isEmpty());
    connect(ui->pushButtonExportPdf, &QPushButton::clicked, this, [this] {
        printListing(PrintDialog::OutputMode::SavePdf);
    });
    connect(ui->pushButtonPrint, &QPushButton::clicked, this, [this] {
        printListing(PrintDialog::OutputMode::Print);
    });
    connect(ui->pushButtonPrintPreview, &QPushButton::clicked, this, [this] {
        printListing(PrintDialog::OutputMode::Preview);
    });
}

DialogUpcomingBirthdays::~DialogUpcomingBirthdays()
{
    delete ui;
}

void DialogUpcomingBirthdays::setTitleTranslation(QString translation)
{
    t_title=translation;
    setWindowTitle(t_title);
}

PrintListingRequest DialogUpcomingBirthdays::printRequest() const
{
    return ReportBuilder::birthdaysPrintRequest(birthdayList, QLocale::system(), windowTitle(), tr("Birthday"));
}

void DialogUpcomingBirthdays::printListing(PrintDialog::OutputMode defaultOutputMode)
{
    PrintOutput::runListing(this, printRequest(), defaultOutputMode, tr("Print Birthdays"));
}
