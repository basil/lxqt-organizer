#ifndef DIALOGACCOUNTSOURCE_H
#define DIALOGACCOUNTSOURCE_H

#include <QDialog>

#include "collectiontypes.h"

namespace Ui {
class DialogAccountSource;
}

class DialogAccountSource : public QDialog
{
    Q_OBJECT

public:
    explicit DialogAccountSource(CollectionKind kind,
                                 const CollectionSource &source,
                                 bool adding,
                                 QWidget *parent = nullptr);
    ~DialogAccountSource() override;

    CollectionSource source() const;

    static CollectionSourceType sourceTypeForPath(CollectionKind kind, const QString &path);

private:
    void chooseDirectory();
    void updateInferredType();

    Ui::DialogAccountSource *ui = nullptr;
    CollectionKind m_kind = CollectionKind::Calendar;
    CollectionSource m_originalSource;
    bool m_adding = false;
};

#endif // DIALOGACCOUNTSOURCE_H
