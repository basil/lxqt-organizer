#ifndef PREFERENCES_H
#define PREFERENCES_H

struct Preferences
{
    int applicationFontSize = 20;
    int dayViewTimeStart = 0;
    int dayViewTimeFinish = 24;

    static Preferences defaults() { return {}; }
};


#endif // PREFERENCES_H
