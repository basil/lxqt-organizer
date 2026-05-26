#ifndef PREFERENCESCONTROLLER_H
#define PREFERENCESCONTROLLER_H

#include "preferences.h"

#include <QObject>
#include <QLocale>

class PreferencesController : public QObject
{
    Q_OBJECT

public:
    explicit PreferencesController(QObject *parent = nullptr);

    const Preferences &preferences() const;
    void setPreferences(const Preferences &preferences);
    QLocale locale() const;
    void setLocale(const QLocale &locale);
    bool quickViewVisible() const;
    void setQuickViewVisible(bool visible);
    bool eventsPaneVisible() const;
    void setEventsPaneVisible(bool visible);
    void updateApplicationFontSize(int fontSize);

Q_SIGNALS:
    void preferencesChanged(const Preferences &preferences);
    void dayViewRangeChanged(int startHour, int finishHour);
    void applicationFontSizeChanged(int fontSize);
    void localeChanged(const QLocale &locale);
    void quickViewVisibleChanged(bool visible);
    void eventsPaneVisibleChanged(bool visible);

private:
    Preferences m_preferences;
    QLocale m_locale = QLocale::system();
    bool m_quickViewVisible = false;
    bool m_eventsPaneVisible = true;
};

#endif // PREFERENCESCONTROLLER_H
