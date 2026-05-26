#ifndef PREFERENCESDIALOG_H
#define PREFERENCESDIALOG_H

#include <QDialog>
#include "preferences.h"

namespace Ui {
class PreferencesDialog;
}

class PreferencesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PreferencesDialog(QWidget *parent = nullptr, const Preferences *thePreferences = nullptr);
    ~PreferencesDialog();

    Preferences preferences() const;

private Q_SLOTS:
    void on_spinBoxApplicationFont_valueChanged(int arg1);

private:
    void setLabelDescriptions();
    int dayViewTimeStart() const;
    int dayViewTimeFinish() const;

    Ui::PreferencesDialog *ui;
};

#endif // PREFERENCESDIALOG_H
