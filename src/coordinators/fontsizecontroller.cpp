#include "fontsizecontroller.h"

#include <QApplication>
#include <QFont>
#include <QWidget>

FontSizeController::FontSizeController(QApplication *application, QObject *parent)
    : QObject(parent)
    , m_application(application)
{}

int FontSizeController::fontSize() const
{
    return m_fontSize;
}

void FontSizeController::setFontSize(int fontSize)
{
    const int bounded = qBound(8, fontSize, 36);
    if (m_fontSize == bounded)
    {
        return;
    }
    m_fontSize = bounded;
    if (m_application)
    {
        QFont font = m_application->font();
        font.setPointSize(qBound(8, bounded, 36));
        m_application->setFont(font);
    }
    Q_EMIT fontSizeChanged(m_fontSize);
}

void FontSizeController::increase()
{
    setFontSize(m_fontSize + 1);
}

void FontSizeController::decrease()
{
    setFontSize(m_fontSize - 1);
}

void FontSizeController::reset()
{
    setFontSize(18);
}

void FontSizeController::applyCalendarFont(QWidget *widget) const
{
    if (!widget)
    {
        return;
    }
    QFont itemFontSize = widget->font();
    itemFontSize.setPixelSize(qBound(9, m_fontSize - 4, 24));
    widget->setFont(itemFontSize);
}
