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

#ifndef DIALOGUPCOMINGSCHEDULE_H
#define DIALOGUPCOMINGSCHEDULE_H

#include <QDate>
#include <QDialog>
#include <QList>
#include <QLocale>
#include <QString>

#include "appointmentreader.h"
#include "collectionservice.h"
#include "printdialog.h"
#include "reportbuilder.h"
#include "taskservice.h"

namespace Ui {
class DialogUpcomingSchedule;
}

class QTreeWidgetItem;

class DialogUpcomingSchedule : public QDialog
{
    Q_OBJECT

public:
    explicit DialogUpcomingSchedule(QWidget *parent,
                                    const AppointmentReader &appointmentReader,
                                    const TaskService &taskService,
                                    const CollectionService &collections);
    ~DialogUpcomingSchedule();

    void setTitleTranslation(QString translation);
    void setLabelUpcomingScheduleTranslation(QString translation);

    QLocale locale = QLocale::English;
    void setLocale(QLocale locale);

private:
    using ListingRange = ReportBuilder::ScheduleRange;
    using ListingWindow = ReportBuilder::ScheduleWindow;
    using ListingEntry = ReportBuilder::ScheduleEntry;

    void setupControls();
    ListingRange selectedRange() const;
    ListingWindow listingWindow() const;
    void refreshListing();
    void addEntryToTree(const ListingEntry &entry);
    QString listingTitle(const ListingWindow &window) const;
    PrintListingRequest printRequest() const;
    void printListing(PrintDialog::OutputMode defaultOutputMode = PrintDialog::OutputMode::Print);

    Ui::DialogUpcomingSchedule *ui;
    const AppointmentReader &m_appointmentReader;
    const TaskService &m_taskService;
    const CollectionService &m_collections;
    QList<ListingEntry> currentEntries;
    QString t_title = QStringLiteral("Upcoming Schedule");
    QString t_label_upcoming_schedule = QStringLiteral("Upcoming Schedule");
};

#endif // DIALOGUPCOMINGSCHEDULE_H
