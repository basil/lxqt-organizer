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

#include "dialogupcomingschedule.h"
#include "ui_dialogupcomingschedule.h"

#include "printoutput.h"

#include <QHeaderView>
#include <QTreeWidgetItem>

namespace {

constexpr int rangeRole = Qt::UserRole;

} // namespace

DialogUpcomingSchedule::DialogUpcomingSchedule(QWidget *parent,
                                               const AppointmentReader &appointmentReader,
                                               const TaskService &taskService,
                                               const CollectionService &collections) :
    QDialog(parent),
    ui(new Ui::DialogUpcomingSchedule),
    m_appointmentReader(appointmentReader),
    m_taskService(taskService),
    m_collections(collections)
{
    ui->setupUi(this);
    setupControls();
    refreshListing();
}

DialogUpcomingSchedule::~DialogUpcomingSchedule()
{
    delete ui;
}

void DialogUpcomingSchedule::setupControls()
{
    setWindowTitle(t_title);
    ui->labelSchedule->setText(t_label_upcoming_schedule);
    ui->dateEditStart->setDate(QDate::currentDate());
    ui->dateEditStart->setCalendarPopup(true);

    ui->comboBoxRange->addItem(tr("One Day"), static_cast<int>(ListingRange::OneDay));
    ui->comboBoxRange->addItem(tr("Seven Days"), static_cast<int>(ListingRange::SevenDays));
    ui->comboBoxRange->addItem(tr("Ten Days"), static_cast<int>(ListingRange::TenDays));
    ui->comboBoxRange->addItem(tr("Thirty Days"), static_cast<int>(ListingRange::ThirtyDays));
    ui->comboBoxRange->addItem(tr("Week"), static_cast<int>(ListingRange::Week));
    ui->comboBoxRange->addItem(tr("Month"), static_cast<int>(ListingRange::Month));
    ui->comboBoxRange->addItem(tr("Year"), static_cast<int>(ListingRange::Year));
    ui->comboBoxRange->addItem(tr("From Calendar"), static_cast<int>(ListingRange::Calendar));
    ui->comboBoxRange->setCurrentIndex(1);

    ui->comboBoxCollection->addItem(tr("All Calendars"), QString());
    for (const Collection &collection : m_collections.calendarList()) {
        ui->comboBoxCollection->addItem(collection.displayName, collection.id);
    }

    ui->pushButtonRefresh->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh")));
    ui->pushButtonPrint->setIcon(QIcon::fromTheme(QStringLiteral("document-print")));
    ui->pushButtonPrint->setText(tr("Print..."));
    ui->pushButtonExportPdf->setIcon(QIcon::fromTheme(QStringLiteral("document-save-as")));
    ui->pushButtonPrintPreview->setIcon(QIcon::fromTheme(QStringLiteral("document-print-preview")));

    ui->treeWidgetSchedule->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->treeWidgetSchedule->setRootIsDecorated(false);
    ui->treeWidgetSchedule->setUniformRowHeights(true);
    ui->treeWidgetSchedule->header()->setStretchLastSection(false);
    ui->treeWidgetSchedule->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    ui->treeWidgetSchedule->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    ui->treeWidgetSchedule->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui->treeWidgetSchedule->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    ui->treeWidgetSchedule->header()->setSectionResizeMode(4, QHeaderView::ResizeToContents);

    connect(ui->dateEditStart, &QDateEdit::dateChanged, this, &DialogUpcomingSchedule::refreshListing);
    connect(ui->comboBoxRange, &QComboBox::currentIndexChanged, this, &DialogUpcomingSchedule::refreshListing);
    connect(ui->comboBoxCollection, &QComboBox::currentIndexChanged, this, &DialogUpcomingSchedule::refreshListing);
    connect(ui->pushButtonRefresh, &QPushButton::clicked, this, &DialogUpcomingSchedule::refreshListing);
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

DialogUpcomingSchedule::ListingRange DialogUpcomingSchedule::selectedRange() const
{
    return static_cast<ListingRange>(ui->comboBoxRange->currentData(rangeRole).toInt());
}

DialogUpcomingSchedule::ListingWindow DialogUpcomingSchedule::listingWindow() const
{
    return ReportBuilder::scheduleWindow(ui->dateEditStart->date(), selectedRange(), locale);
}

void DialogUpcomingSchedule::refreshListing()
{
    const ListingWindow window = listingWindow();
    const QString collectionId = ui->comboBoxCollection->currentData().toString();
    currentEntries = ReportBuilder::scheduleEntries(m_appointmentReader,
                                                    m_taskService,
                                                    m_collections.calendarList(),
                                                    window,
                                                    collectionId,
                                                    locale);

    ui->treeWidgetSchedule->clear();
    for (const ListingEntry &entry : currentEntries) {
        addEntryToTree(entry);
    }

    ui->labelSchedule->setText(listingTitle(window));
    const bool hasEntries = !currentEntries.isEmpty();
    ui->pushButtonPrint->setEnabled(hasEntries);
    ui->pushButtonPrintPreview->setEnabled(hasEntries);
    ui->pushButtonExportPdf->setEnabled(hasEntries);
}

void DialogUpcomingSchedule::addEntryToTree(const ListingEntry &entry)
{
    QTreeWidgetItem *item = new QTreeWidgetItem(ui->treeWidgetSchedule);
    for (int column = 0; column < entry.values.size(); ++column) {
        item->setText(column, entry.values.at(column));
    }
}

QString DialogUpcomingSchedule::listingTitle(const ListingWindow &window) const
{
    const QString collection = ui->comboBoxCollection->currentData().toString().isEmpty()
            ? tr("all calendars")
            : ui->comboBoxCollection->currentText();
    return ReportBuilder::scheduleTitle(window, locale, collection);
}

PrintListingRequest DialogUpcomingSchedule::printRequest() const
{
    return ReportBuilder::schedulePrintRequest(currentEntries, ui->labelSchedule->text(), locale);
}

void DialogUpcomingSchedule::printListing(PrintDialog::OutputMode defaultOutputMode)
{
    PrintOutput::runListing(this, printRequest(), defaultOutputMode, tr("Print Listing"));
}

void DialogUpcomingSchedule::setTitleTranslation(QString translation)
{
    t_title = translation;
    setWindowTitle(t_title);
}

void DialogUpcomingSchedule::setLabelUpcomingScheduleTranslation(QString translation)
{
    t_label_upcoming_schedule = translation;
    refreshListing();
}

void DialogUpcomingSchedule::setLocale(QLocale locale)
{
    this->locale = locale;
    ui->dateEditStart->setLocale(locale);
    refreshListing();
}
