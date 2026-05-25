#ifndef PREFERENCES_H
#define PREFERENCES_H

#include <QList>

struct Preferences {

    Preferences(
                int playAudio=0,

                int applicationFontSize=20,
                int defaultEarlyWarningDays=1,
                const QList<int> &defaultAlarmMinutes=QList<int>({0, 5, 10, 15}),
                int dayViewTimeStart=0,
                int dayViewTimeFinish=24,
                bool keepRunningInTray=false
            ):

        m_playAudio(playAudio),        
        m_applicationFontSize(applicationFontSize),
        m_defaultEarlyWarningDays(defaultEarlyWarningDays),
        m_defaultAlarmMinutes(defaultAlarmMinutes),
        m_dayViewTimeStart(dayViewTimeStart),
        m_dayViewTimeFinish(dayViewTimeFinish),
        m_keepRunningInTray(keepRunningInTray)

    {
    }

    int m_playAudio;    
    int m_applicationFontSize;
    int m_defaultEarlyWarningDays;
    QList<int> m_defaultAlarmMinutes;
    int m_dayViewTimeStart;
    int m_dayViewTimeFinish;
    bool m_keepRunningInTray;
};


#endif // PREFERENCES_H
