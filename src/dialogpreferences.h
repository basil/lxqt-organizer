#ifndef DIALOGPREFERENCES_H
#define DIALOGPREFERENCES_H

#include <QDialog>
#include "preferences.h"

namespace Ui {
class DialogPreferences;
}

class DialogPreferences : public QDialog
{
    Q_OBJECT

public:
    explicit DialogPreferences(QWidget *parent = nullptr, Preferences *thePreferences=nullptr);
    ~DialogPreferences();

    int defaultApplicationFontSize=20;
    int getApplicationFont();

    int playAudio=1;
    int isPlayAudio();

    int defaultEarlyWarningDays=1;
    int getDefaultEarlyWarningDays();

    QList<int> defaultAlarmMinutes;
    QList<int> getDefaultAlarmMinutes();

    bool keepRunningInTray = false;
    bool isKeepRunningInTrayEnabled() const;

    int getDayViewTimeStart() const;
    int getDayViewTimeFinish() const;

    QString t_title=QStringLiteral("Preferences");
    QString t_font_size=QStringLiteral("Calendar font size:");

    QString t_play_audio=QStringLiteral("Play reminder sounds");


    void SetLableDescriptions();

private Q_SLOTS:
    void on_spinBoxApplicationFont_valueChanged(int arg1);

    void on_checkBoxPlayAudio_stateChanged(int arg1);  

    void on_spinBoxDefaultEarlyWarning_valueChanged(int arg1);

private:
    Ui::DialogPreferences *ui;
};

#endif // DIALOGPREFERENCES_H
