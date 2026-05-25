#include "dialogaccountsource.h"
#include "ui_dialogaccountsource.h"

#include "collectionutils.h"

#include <QColor>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QToolButton>

namespace {

using CollectionUtils::directoryLooksLikeVdir;
using CollectionUtils::expandPath;

QString displayPathForSource(const CollectionSource &source)
{
    return source.path;
}

bool directoryHasChildVdirs(const QString &path, CollectionKind kind)
{
    const QDir dir(path);
    const QFileInfoList children = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name);
    for (const QFileInfo &child : children)
    {
        if (directoryLooksLikeVdir(child.absoluteFilePath(), kind))
        {
            return true;
        }
    }
    return false;
}

QString normalizedSourcePath(const QString &path)
{
    return QDir::cleanPath(path);
}

} // namespace

DialogAccountSource::DialogAccountSource(CollectionKind kind,
                                         const CollectionSource &source,
                                         bool adding,
                                         QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::DialogAccountSource)
    , m_kind(kind)
    , m_originalSource(source)
    , m_adding(adding)
{
    ui->setupUi(this);
    setWindowTitle(adding ? tr("Add Source") : tr("Edit Source"));

    ui->lineEditName->setText(source.displayName);
    ui->lineEditPath->setText(displayPathForSource(source));
    ui->labelTypeValue->setText(source.type == CollectionSourceType::Vdir ? tr("Vdir") : tr("Discover"));
    const QString initialColor = CollectionUtils::normalizedHexColor(source.color);
    ui->colorButton->setColor(QColor(initialColor.isEmpty() ? CollectionUtils::defaultColor(kind) : initialColor));
    ui->checkBoxReadOnly->setChecked(source.readOnly);
    ui->checkBoxIgnoreAlarms->setText(tr("&Ignore appointment alarms from this source"));
    ui->checkBoxIgnoreAlarms->setChecked(kind == CollectionKind::Calendar && source.ignoreAlarms);
    ui->checkBoxIgnoreAlarms->setVisible(kind == CollectionKind::Calendar);

    if (adding)
    {
        updateInferredType();
    }

    connect(ui->lineEditPath, &QLineEdit::textChanged, this, &DialogAccountSource::updateInferredType);
    connect(ui->toolButtonBrowse, &QToolButton::clicked, this, &DialogAccountSource::chooseDirectory);
}

DialogAccountSource::~DialogAccountSource()
{
    delete ui;
}

CollectionSource DialogAccountSource::source() const
{
    CollectionSource edited = m_originalSource;
    edited.kind = m_kind;
    edited.displayName = ui->lineEditName->text().trimmed();
    edited.path = normalizedSourcePath(ui->lineEditPath->text().trimmed());
    edited.type = m_adding ? sourceTypeForPath(m_kind, edited.path) : m_originalSource.type;
    edited.color = ui->colorButton->color().name(QColor::HexRgb);
    edited.readOnly = ui->checkBoxReadOnly->isChecked();
    edited.ignoreAlarms = m_kind == CollectionKind::Calendar && ui->checkBoxIgnoreAlarms->isChecked();
    edited.writeMetadata =
        edited.type == CollectionSourceType::Vdir && (m_adding || edited.displayName != m_originalSource.displayName ||
                                                      CollectionUtils::normalizedHexColor(edited.color) !=
                                                          CollectionUtils::normalizedHexColor(m_originalSource.color));
    return edited;
}

CollectionSourceType DialogAccountSource::sourceTypeForPath(CollectionKind kind, const QString &path)
{
    const QString expanded = expandPath(path);
    if (QFileInfo(expanded).isDir() && !directoryLooksLikeVdir(expanded, kind) &&
        directoryHasChildVdirs(expanded, kind))
    {
        return CollectionSourceType::Discover;
    }

    return CollectionSourceType::Vdir;
}

void DialogAccountSource::chooseDirectory()
{
    QString initialPath = expandPath(ui->lineEditPath->text());
    if (!QFileInfo(initialPath).isDir())
    {
        initialPath = QDir::homePath();
    }

    const QString directory = QFileDialog::getExistingDirectory(this, tr("Choose Directory"), initialPath);
    if (directory.isEmpty())
    {
        return;
    }

    ui->lineEditPath->setText(QDir::cleanPath(directory));
}

void DialogAccountSource::updateInferredType()
{
    const CollectionSourceType type = sourceTypeForPath(m_kind, ui->lineEditPath->text());
    ui->labelTypeValue->setText(type == CollectionSourceType::Vdir ? tr("Vdir") : tr("Discover"));
}
