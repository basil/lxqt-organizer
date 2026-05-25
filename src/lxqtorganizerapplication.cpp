/***************************************************************************
 *   Author Basil Crow                                                     *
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
#include "lxqtorganizerapplication.h"
#include "appointmentreader.h"
#include "collectioncatalog.h"
#include "collectionservice.h"
#include "contactservice.h"
#include "organizerapplicationcontext.h"
#include "printrenderer.h"
#include "reportbuilder.h"
#include "reminderservice.h"
#include "mainwindow.h"
#include "lxqtorganizerapplicationadaptor.h"
#include "taskservice.h"
#include "trayiconcontroller.h"
#include "vdirioscheduler.h"

#include <LXQt/Settings>

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

#include <cstdio>
#include <memory>

#if defined(Q_OS_UNIX)
#include <unistd.h>
#endif

namespace {

const char serviceName[] = "org.lxqt.lxqt-organizer";
const char ifaceName[] = "org.lxqt.LXQtOrganizer.Application";
const char objectPath[] = "/Application";

bool isCliPrintRequest(const QStringList &arguments)
{
    return arguments.contains(QStringLiteral("-print"))
            || arguments.contains(QStringLiteral("-list"))
            || arguments.contains(QStringLiteral("-show"));
}

QString lockPathForRoot(const QString &root, const QString &subdir)
{
    if (root.isEmpty()) {
        return QString();
    }

    QDir dir(root);
    if (!dir.mkpath(subdir)) {
        return QString();
    }
    return dir.filePath(subdir + QStringLiteral("/instance.lock"));
}

QString fallbackInstanceLockPath()
{
    const QString subdir = QStringLiteral("lxqt-organizer");

    QString path = lockPathForRoot(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation), subdir);
    if (!path.isEmpty()) {
        return path;
    }

    path = lockPathForRoot(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation), subdir);
    if (!path.isEmpty()) {
        return path;
    }

    QString tempSubdir = subdir;
#if defined(Q_OS_UNIX)
    tempSubdir = QStringLiteral("lxqt-organizer-%1").arg(static_cast<qulonglong>(::getuid()));
#endif
    return lockPathForRoot(QStandardPaths::writableLocation(QStandardPaths::TempLocation), tempSubdir);
}

void printCliUsage()
{
    QTextStream err(stderr);
    err << "Usage: lxqt-organizer [options]\n"
        << "      -date <date>              ; Start print range on specified date\n"
        << "      -print (number|month)     ; Generate calendar-sheet PDF on stdout\n"
        << "      -print contacts           ; Generate contacts PDF on stdout\n"
        << "      -print birthdays          ; Generate upcoming birthdays PDF on stdout\n"
        << "      -print schedule           ; Generate upcoming schedule PDF on stdout\n"
        << "      -list                     ; Generate one-day schedule PDF on stdout\n"
        << "      -show +<days>             ; Generate schedule PDF for specified range\n"
        << "      -range one|seven|ten|thirty|week|month|year|calendar\n"
        << "      -output <file.pdf>        ; Write -print output to a PDF file\n";
}

bool keepRunningInTraySetting()
{
    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    settings.beginGroup(QStringLiteral("CoreSettings"));
    const bool enabled = settings.value(QStringLiteral("KeepRunningInTray"), false).toBool();
    settings.endGroup();
    return enabled;
}

bool playAudioSetting()
{
    LXQt::Settings settings(QStringLiteral("lxqt-organizer"));
    settings.beginGroup(QStringLiteral("CoreSettings"));
    const bool enabled = settings.value(QStringLiteral("PlayAudio"), true).toInt() == 1;
    settings.endGroup();
    return enabled;
}

QDate parseCliDate(const QString &value)
{
    QDate date = QDate::fromString(value, Qt::ISODate);
    if (date.isValid()) {
        return date;
    }
    date = QDate::fromString(value, QStringLiteral("yyyyMMdd"));
    if (date.isValid()) {
        return date;
    }

    const QStringList formats = {
        QStringLiteral("d/M/yyyy"),
        QStringLiteral("d/MM/yyyy"),
        QStringLiteral("M/d/yyyy"),
        QStringLiteral("MM/d/yyyy"),
        QStringLiteral("d/MMM/yyyy"),
        QStringLiteral("d-MMM-yyyy")
    };
    for (const QString &format : formats) {
        date = QLocale::system().toDate(value, format);
        if (date.isValid()) {
            return date;
        }
        date = QLocale::c().toDate(value, format);
        if (date.isValid()) {
            return date;
        }
    }

    const QRegularExpression textMonth(QStringLiteral("^(\\d{1,2})/([A-Za-z]+)/((?:\\d{2})?\\d{2})$"));
    const QRegularExpressionMatch match = textMonth.match(value);
    if (match.hasMatch()) {
        const QString monthText = match.captured(2).toLower();
        int month = 0;
        for (int i = 1; i <= 12; ++i) {
            const QString shortName = QLocale::c().monthName(i, QLocale::ShortFormat).toLower();
            const QString longName = QLocale::c().monthName(i, QLocale::LongFormat).toLower();
            if (shortName.startsWith(monthText) || longName.startsWith(monthText)) {
                month = i;
                break;
            }
        }
        if (month > 0) {
            int year = match.captured(3).toInt();
            if (year < 100) {
                year += 1900;
            }
            return QDate(year, month, match.captured(1).toInt());
        }
    }

    return {};
}

[[noreturn]] void exitWithCliError(const QString &message)
{
    QTextStream err(stderr);
    if (!message.isEmpty()) {
        err << message << '\n';
    }
    printCliUsage();
    std::exit(1);
}

enum class CliReport {
    None,
    Calendar,
    Contacts,
    Birthdays,
    Schedule
};

bool runCliPrint(const QStringList &arguments)
{
    QDate startDate = QDate::currentDate();
    QString printSpec;
    QString outputFile;
    QString scheduleRange = QStringLiteral("seven");
    CliReport report = CliReport::None;

    for (int i = 0; i < arguments.size(); ++i) {
        const QString arg = arguments.at(i);
        if (arg == QLatin1String("-date")) {
            if (++i >= arguments.size()) {
                exitWithCliError(QStringLiteral("Missing date after -date."));
            }
            startDate = parseCliDate(arguments.at(i));
            if (!startDate.isValid()) {
                exitWithCliError(QStringLiteral("Invalid date: %1").arg(arguments.at(i)));
            }
        } else if (arg == QLatin1String("-print")) {
            if (++i >= arguments.size()) {
                exitWithCliError(QStringLiteral("Missing range after -print."));
            }
            printSpec = arguments.at(i);
            const QString lowerSpec = printSpec.toLower();
            if (lowerSpec == QLatin1String("contacts")) {
                report = CliReport::Contacts;
            } else if (lowerSpec == QLatin1String("birthdays")) {
                report = CliReport::Birthdays;
            } else if (lowerSpec == QLatin1String("schedule")) {
                report = CliReport::Schedule;
            } else {
                report = CliReport::Calendar;
            }
        } else if (arg == QLatin1String("-list")) {
            report = CliReport::Schedule;
            scheduleRange = QStringLiteral("one");
        } else if (arg == QLatin1String("-show")) {
            if (++i >= arguments.size()) {
                exitWithCliError(QStringLiteral("Missing range after -show."));
            }
            const QString spec = arguments.at(i);
            const QRegularExpressionMatch match = QRegularExpression(QStringLiteral("^\\+([0-9]+)$")).match(spec);
            if (!match.hasMatch()) {
                exitWithCliError(QStringLiteral("Invalid -show range: %1").arg(spec));
            }
            report = CliReport::Schedule;
            scheduleRange = match.captured(1);
        } else if (arg == QLatin1String("-range")) {
            if (++i >= arguments.size()) {
                exitWithCliError(QStringLiteral("Missing range after -range."));
            }
            scheduleRange = arguments.at(i);
        } else if (arg == QLatin1String("-output") || arg == QLatin1String("-o")) {
            if (++i >= arguments.size()) {
                exitWithCliError(QStringLiteral("Missing file after %1.").arg(arg));
            }
            outputFile = arguments.at(i);
        } else {
            exitWithCliError(QStringLiteral("Unknown option: %1").arg(arg));
        }
    }

    if (report == CliReport::None) {
        return false;
    }

    CollectionCatalog catalog;
    if (!CollectionCatalog::load(&catalog)) {
        QTextStream(stderr) << "Could not load calendars.\n";
        std::exit(1);
    }
    const std::shared_ptr<const CollectionCatalog> catalogSnapshot =
            std::make_shared<const CollectionCatalog>(std::move(catalog));
    VdirIoScheduler vdirIoScheduler;
    const CollectionService collectionService(catalogSnapshot, vdirIoScheduler);
    const AppointmentReader appointmentReader(collectionService, vdirIoScheduler);
    const TaskService taskService(collectionService, vdirIoScheduler);
    const ContactService contactService(collectionService, vdirIoScheduler);

    QByteArray pdf;
    auto writeOutput = [&outputFile](const QByteArray &data) {
        if (!outputFile.isEmpty()) {
            QFile file(outputFile);
            if (!file.open(QIODevice::WriteOnly)) {
                QTextStream(stderr) << "Could not write PDF to " << outputFile << ".\n";
                std::exit(1);
            }
            file.write(data);
            return true;
        }
        std::fwrite(data.constData(), 1, static_cast<size_t>(data.size()), stdout);
        std::fflush(stdout);
        return true;
    };

    if (report == CliReport::Calendar) {
        PrintOptions options;
        options.startDate = startDate;
        if (printSpec == QLatin1String("month")) {
            options.range = PrintOptions::Range::Month;
        } else {
            bool ok = false;
            const int count = printSpec.toInt(&ok);
            if (!ok || count < 1) {
                exitWithCliError(QStringLiteral("Invalid -print range: %1").arg(printSpec));
            }
            options.range = PrintOptions::Range::Days;
            options.dayCount = count;
        }

        PrintRequest request;
        request.options = options;
        request.locale = QLocale::system();
        request.mondayFirst = request.locale.firstDayOfWeek() == Qt::Monday;
        const QPair<QDate, QDate> range = PrintRenderer::dateRange(options);
        request.appointments = appointmentReader.appointmentOccurrencesInDateRange(range.first, range.second);
        request.tasks = taskService.taskSnapshots();
        pdf = PrintRenderer::renderPdfData(request);
    } else {
        PrintListingRequest request;
        const QLocale locale = QLocale::system();
        if (report == CliReport::Contacts) {
            request = ReportBuilder::contactsPrintRequest(contactService, locale);
        } else if (report == CliReport::Birthdays) {
            request = ReportBuilder::birthdaysPrintRequest(contactService.contactSnapshots(), startDate, locale);
        } else {
            request = ReportBuilder::schedulePrintRequest(appointmentReader,
                                                          taskService,
                                                          collectionService.calendarList(),
                                                          startDate,
                                                          scheduleRange,
                                                          locale);
        }
        pdf = PrintRenderer::renderListingPdfData(request);
    }

    if (pdf.isEmpty()) {
        QTextStream(stderr) << "Could not render PDF.\n";
        std::exit(1);
    }
    return writeOutput(pdf);
}

} // namespace

LXQtOrganizerApplication::LXQtOrganizerApplication(int &argc, char **argv) :
    LXQt::Application(argc, argv),
    isPrimaryInstance_(false),
    context_(new OrganizerApplicationContext)
{
    setApplicationName(QStringLiteral("lxqt-organizer"));
    setDesktopFileName(QStringLiteral("lxqt-organizer"));

    const QString versionInfo = QStringLiteral(LXQT_ORGANIZER_VERSION
                                               "\nliblxqt   " LXQT_VERSION
                                               "\nQt        " QT_VERSION_STR);
    setApplicationVersion(versionInfo);
}

LXQtOrganizerApplication::~LXQtOrganizerApplication()
{
    while (!windows_.isEmpty())
    {
        delete windows_.takeLast();
    }
}

bool LXQtOrganizerApplication::init()
{
    if (isCliPrintRequest(arguments().mid(1))) {
        return parseCommandLine();
    }

    QDBusConnection dbus = QDBusConnection::sessionBus();
    if (dbus.isConnected() && dbus.registerService(QLatin1String(serviceName)))
    {
        isPrimaryInstance_ = true;
        new LXQtOrganizerApplicationAdaptor(this);
        dbus.registerObject(QLatin1String(objectPath), this);
    }
    else if (!dbus.isConnected())
    {
        if (!acquireFallbackInstanceLock()) {
            return false;
        }
        isPrimaryInstance_ = true;
    }

    if (isPrimaryInstance_) {
        trayIconController_.reset(new TrayIconController(*this));
        setTrayPreferenceEnabled(keepRunningInTraySetting());
    }

    return parseCommandLine();
}

bool LXQtOrganizerApplication::acquireFallbackInstanceLock()
{
    const QString lockPath = fallbackInstanceLockPath();
    if (lockPath.isEmpty()) {
        QTextStream(stderr) << "Could not create single-instance lock directory.\n";
        return false;
    }

    fallbackInstanceLock_.reset(new QLockFile(lockPath));
    if (fallbackInstanceLock_->tryLock(0)) {
        return true;
    }

    qint64 pid = 0;
    QString hostname;
    QString appname;
    QTextStream err(stderr);
    if (fallbackInstanceLock_->getLockInfo(&pid, &hostname, &appname)) {
        err << "Another lxqt-organizer instance is already running"
            << " (pid " << pid << " on " << hostname << "),"
            << " and DBus is unavailable; cannot activate it.\n";
    } else {
        err << "Could not acquire single-instance lock at " << lockPath
            << ", and DBus is unavailable.\n";
    }
    fallbackInstanceLock_.reset();
    return false;
}

bool LXQtOrganizerApplication::parseCommandLine()
{
    const QStringList rawArguments = arguments().mid(1);
    if (isCliPrintRequest(rawArguments)) {
        runCliPrint(rawArguments);
        return false;
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("LXQt Organizer"));
    parser.addVersionOption();
    parser.addHelpOption();

    QCommandLineOption newWindowOption(QStringLiteral("win"),
                                       tr("Open new window"));
    parser.addOption(newWindowOption);

    parser.process(*this);

    if (isPrimaryInstance_)
    {
        newWindow();
        return true;
    }

    QDBusInterface iface(QLatin1String(serviceName),
                         QLatin1String(objectPath),
                         QLatin1String(ifaceName),
                         QDBusConnection::sessionBus(),
                         this);
    if (parser.isSet(newWindowOption))
        iface.call(QStringLiteral("newWindow"));
    else
        iface.call(QStringLiteral("activateWindow"));

    return false;
}

void LXQtOrganizerApplication::newWindow()
{
    auto *window = new MainWindow(*context_);
    window->setAttribute(Qt::WA_DeleteOnClose);
    ensureReminderService();
    connect(window, &MainWindow::trayPreferenceChanged, this, &LXQtOrganizerApplication::setTrayPreferenceEnabled);
    connect(window, &MainWindow::reminderAudioPreferenceChanged, reminderService_.data(), &ReminderService::setPlayAudioEnabled);
    connect(window, &MainWindow::reminderDataChanged, reminderService_.data(), &ReminderService::refreshNow);
    connect(window, &QObject::destroyed, this, [this, window] {
        windows_.removeAll(window);
        updateTrayWindowAction();
    });
    windows_.append(window);
    showWindow(window);
}

void LXQtOrganizerApplication::activateWindow()
{
    showWindow(windowForTrayAction());
}

void LXQtOrganizerApplication::setTrayPreferenceEnabled(bool enabled)
{
    trayPreferenceEnabled_ = enabled;
    const bool effectiveEnabled = isTrayEffectivelyEnabled();
    if (!effectiveEnabled && !hasVisibleWindows() && !windows_.isEmpty()) {
        showWindow(windowForTrayAction());
    }

    if (trayIconController_) {
        trayIconController_->setEnabled(effectiveEnabled);
    }
    setQuitOnLastWindowClosed(!effectiveEnabled);
    updateTrayWindowAction();
}

bool LXQtOrganizerApplication::shouldHideWindowToTray(MainWindow *window) const
{
    if (explicitQuit_ || !window || !isTrayEffectivelyEnabled()) {
        return false;
    }

    int visibleWindowCount = 0;
    for (const QPointer<MainWindow> &candidate : windows_) {
        if (!candidate.isNull() && candidate->isVisible()) {
            ++visibleWindowCount;
        }
    }
    return visibleWindowCount <= 1;
}

void LXQtOrganizerApplication::hideWindowToTray(MainWindow *window)
{
    if (!window) {
        return;
    }

    window->hide();
    updateTrayWindowAction();
}

bool LXQtOrganizerApplication::hasVisibleWindows() const
{
    for (const QPointer<MainWindow> &window : windows_) {
        if (!window.isNull() && window->isVisible()) {
            return true;
        }
    }
    return false;
}

void LXQtOrganizerApplication::toggleTrayWindowVisibility()
{
    if (hasVisibleWindows()) {
        hideVisibleWindowsToTray();
        return;
    }

    showWindow(windowForTrayAction());
}

void LXQtOrganizerApplication::createAppointmentFromTray()
{
    if (MainWindow *window = windowForTrayAction()) {
        showWindow(window);
        window->createAppointmentFromTray();
    }
}

void LXQtOrganizerApplication::createTaskFromTray()
{
    if (MainWindow *window = windowForTrayAction()) {
        showWindow(window);
        window->createTaskFromTray();
    }
}

void LXQtOrganizerApplication::showUpcomingScheduleFromTray()
{
    if (MainWindow *window = windowForTrayAction()) {
        showWindow(window);
        window->showUpcomingScheduleFromTray();
    }
}

void LXQtOrganizerApplication::showPreferencesFromTray()
{
    if (MainWindow *window = windowForTrayAction()) {
        showWindow(window);
        window->showPreferencesFromTray();
    }
}

void LXQtOrganizerApplication::quitFromTray()
{
    explicitQuit_ = true;
    setQuitOnLastWindowClosed(true);
    quit();
}

bool LXQtOrganizerApplication::isTrayEffectivelyEnabled() const
{
    return trayPreferenceEnabled_
            && trayIconController_
            && trayIconController_->isAvailable();
}

void LXQtOrganizerApplication::ensureReminderService()
{
    if (reminderService_) {
        return;
    }

    reminderService_.reset(new ReminderService(*context_, this));
    reminderService_->setPlayAudioEnabled(playAudioSetting());
    reminderService_->start();
}

MainWindow *LXQtOrganizerApplication::windowForTrayAction()
{
    windows_.removeAll(nullptr);
    if (windows_.isEmpty()) {
        newWindow();
    }

    windows_.removeAll(nullptr);
    return windows_.isEmpty() ? nullptr : windows_.constLast();
}

void LXQtOrganizerApplication::showWindow(MainWindow *window)
{
    if (!window) {
        return;
    }

    window->show();
    window->raise();
    window->activateWindow();
    updateTrayWindowAction();
}

void LXQtOrganizerApplication::hideVisibleWindowsToTray()
{
    if (!isTrayEffectivelyEnabled()) {
        return;
    }

    for (const QPointer<MainWindow> &window : windows_) {
        if (!window.isNull() && window->isVisible()) {
            window->hide();
        }
    }
    updateTrayWindowAction();
}

void LXQtOrganizerApplication::updateTrayWindowAction()
{
    if (trayIconController_) {
        trayIconController_->updateWindowAction();
    }
}
