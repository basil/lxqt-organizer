#ifndef FONTSIZECONTROLLER_H
#define FONTSIZECONTROLLER_H

#include <QObject>

class QApplication;
class QWidget;

class FontSizeController : public QObject
{
    Q_OBJECT

public:
    explicit FontSizeController(QApplication *application, QObject *parent = nullptr);

    int fontSize() const;
    void setFontSize(int fontSize);
    void increase();
    void decrease();
    void reset();
    void applyCalendarFont(QWidget *widget) const;

Q_SIGNALS:
    void fontSizeChanged(int fontSize);

private:
    QApplication *m_application = nullptr;
    int m_fontSize = 18;
};

#endif // FONTSIZECONTROLLER_H
