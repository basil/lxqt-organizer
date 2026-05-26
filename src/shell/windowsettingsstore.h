#ifndef WINDOWSETTINGSSTORE_H
#define WINDOWSETTINGSSTORE_H

#include "preferences.h"

#include <QByteArray>
#include <QObject>

class QMainWindow;
class QSplitter;

class WindowSettingsStore : public QObject
{
    Q_OBJECT

public:
    struct Snapshot
    {
        Preferences preferences;
        QByteArray geometry;
        QByteArray calendarSplitterState;
        bool eventsPaneVisible = true;
    };

    explicit WindowSettingsStore(QObject *parent = nullptr);

    Snapshot load(const Preferences &fallbackPreferences = Preferences()) const;
    void save(const Snapshot &snapshot) const;
    void restoreWindowGeometry(QMainWindow *window, const QByteArray &geometry) const;
    void saveWindowGeometry(QMainWindow *window, Snapshot *snapshot) const;
};

#endif // WINDOWSETTINGSSTORE_H
