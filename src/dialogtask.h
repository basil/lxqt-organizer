#ifndef DIALOGTASK_H
#define DIALOGTASK_H

#include "calendareditordata.h"

#include <QDialog>
#include <QList>
#include <QLocale>
#include <QPair>
#include <QString>

#include <memory>

namespace Ui {
class DialogTask;
}

class DialogTask : public QDialog
{
    Q_OBJECT

public:
    struct State
    {
        TaskFields data;
        QString windowTitle;
        QList<QPair<QString, QString>> collectionOptions;
        int currentCollectionIndex = 0;
        QLocale locale = QLocale::system();
    };

    explicit DialogTask(QWidget *parent, const State &state);
    ~DialogTask() override;

    TaskFields data() const;

protected:
    void accept() override;

private:
    void setupUi(const State &state);
    void setData(const TaskFields &data);
    void setDueControlsEnabled(bool enabled);

    std::unique_ptr<Ui::DialogTask> ui;
};

#endif // DIALOGTASK_H
