#include "windowsettingsstore.h"

#include <LXQt/Settings>

#include <QMainWindow>

namespace {
constexpr auto kSettingsGroup = "lxqt-organizer";
}

WindowSettingsStore::WindowSettingsStore(QObject *parent)
    : QObject(parent)
{}

WindowSettingsStore::Snapshot WindowSettingsStore::load(const Preferences &fallbackPreferences) const
{
    LXQt::Settings settings(QString::fromLatin1(kSettingsGroup));
    settings.beginGroup(QStringLiteral("CoreSettings"));

    Snapshot snapshot;
    snapshot.preferences = fallbackPreferences;
    snapshot.preferences.applicationFontSize =
        settings.value(QStringLiteral("ApplicationFontSize"), snapshot.preferences.applicationFontSize).toInt();
    snapshot.preferences.dayViewTimeStart = qBound(
        0, settings.value(QStringLiteral("DayviewTimeStart"), snapshot.preferences.dayViewTimeStart).toInt(), 23);
    snapshot.preferences.dayViewTimeFinish =
        qBound(snapshot.preferences.dayViewTimeStart + 1,
               settings.value(QStringLiteral("DayviewTimeFinish"), snapshot.preferences.dayViewTimeFinish).toInt(),
               24);
    snapshot.geometry = settings.value(QStringLiteral("geometry")).toByteArray();
    snapshot.eventsPaneVisible =
        settings.value(QStringLiteral("EventsPaneVisible"), snapshot.eventsPaneVisible).toBool();
    snapshot.calendarSplitterState = settings.value(QStringLiteral("CalendarSplitterState")).toByteArray();
    settings.endGroup();
    return snapshot;
}

void WindowSettingsStore::save(const Snapshot &snapshot) const
{
    LXQt::Settings settings(QString::fromLatin1(kSettingsGroup));
    settings.beginGroup(QStringLiteral("CoreSettings"));
    settings.setValue(QStringLiteral("ApplicationFontSize"), snapshot.preferences.applicationFontSize);
    settings.setValue(QStringLiteral("DayviewTimeStart"), snapshot.preferences.dayViewTimeStart);
    settings.setValue(QStringLiteral("DayviewTimeFinish"), snapshot.preferences.dayViewTimeFinish);
    if (!snapshot.geometry.isEmpty())
    {
        settings.setValue(QStringLiteral("geometry"), snapshot.geometry);
    }
    settings.setValue(QStringLiteral("EventsPaneVisible"), snapshot.eventsPaneVisible);
    settings.setValue(QStringLiteral("CalendarSplitterState"), snapshot.calendarSplitterState);
    settings.endGroup();
}

void WindowSettingsStore::restoreWindowGeometry(QMainWindow *window, const QByteArray &geometry) const
{
    if (window && !geometry.isEmpty())
    {
        window->restoreGeometry(geometry);
    }
}

void WindowSettingsStore::saveWindowGeometry(QMainWindow *window, Snapshot *snapshot) const
{
    if (window && snapshot)
    {
        snapshot->geometry = window->saveGeometry();
    }
}
