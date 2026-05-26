#include "preferencescontroller.h"

PreferencesController::PreferencesController(QObject *parent)
    : QObject(parent)
{}

const Preferences &PreferencesController::preferences() const
{
    return m_preferences;
}

QLocale PreferencesController::locale() const
{
    return m_locale;
}

void PreferencesController::setLocale(const QLocale &locale)
{
    if (m_locale == locale)
    {
        return;
    }
    m_locale = locale;
    Q_EMIT localeChanged(m_locale);
}

bool PreferencesController::quickViewVisible() const
{
    return m_quickViewVisible;
}

void PreferencesController::setQuickViewVisible(bool visible)
{
    if (m_quickViewVisible == visible)
    {
        return;
    }
    m_quickViewVisible = visible;
    Q_EMIT quickViewVisibleChanged(m_quickViewVisible);
}

bool PreferencesController::eventsPaneVisible() const
{
    return m_eventsPaneVisible;
}

void PreferencesController::setEventsPaneVisible(bool visible)
{
    if (m_eventsPaneVisible == visible)
    {
        return;
    }
    m_eventsPaneVisible = visible;
    Q_EMIT eventsPaneVisibleChanged(m_eventsPaneVisible);
}

void PreferencesController::setPreferences(const Preferences &preferences)
{
    const Preferences previous = m_preferences;
    m_preferences = preferences;

    Q_EMIT preferencesChanged(m_preferences);
    if (previous.dayViewTimeStart != m_preferences.dayViewTimeStart ||
        previous.dayViewTimeFinish != m_preferences.dayViewTimeFinish)
    {
        Q_EMIT dayViewRangeChanged(m_preferences.dayViewTimeStart, m_preferences.dayViewTimeFinish);
    }
    if (previous.applicationFontSize != m_preferences.applicationFontSize)
    {
        Q_EMIT applicationFontSizeChanged(m_preferences.applicationFontSize);
    }
}

void PreferencesController::updateApplicationFontSize(int fontSize)
{
    Preferences updated = m_preferences;
    updated.applicationFontSize = fontSize;
    setPreferences(updated);
}
