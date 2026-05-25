#include "collectionsourcepage.h"
#include "ui_collectionsourcepage.h"

#include "collectionsourcedelegate.h"
#include "collectionsourcemodel.h"

#include <QAction>
#include <QComboBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMenu>
#include <QSignalBlocker>
#include <QTableView>
#include <QVariant>
#include <QtGlobal>

CollectionSourcePage::CollectionSourcePage(CollectionKind kind, const QList<CollectionSource> &sources, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CollectionSourcePage)
    , m_kind(kind)
{
    ui->setupUi(this);
    ui->labelDefault->setText(kind == CollectionKind::Calendar ? tr("&Default calendar") : tr("&Default address book"));

    m_sourceModel = new CollectionSourceModel(this);
    m_sourceModel->setSources(sources);

    setupSourceView();
    setupActions();
    connectSignals();
    updateActions();
}

CollectionSourcePage::~CollectionSourcePage()
{
    delete ui;
}

const QList<CollectionSource> &CollectionSourcePage::sources() const
{
    return m_sourceModel->sources();
}

void CollectionSourcePage::setSources(const QList<CollectionSource> &sources)
{
    m_sourceModel->setSources(sources);
}

bool CollectionSourcePage::selectedSource(CollectionSource *source) const
{
    if (!source)
    {
        return false;
    }

    const CollectionSource *selected = m_sourceModel->sourceAt(selectedRow());
    if (!selected)
    {
        return false;
    }

    *source = *selected;
    return true;
}

bool CollectionSourcePage::appendSource(const CollectionSource &source)
{
    const int row = m_sourceModel->rowCount();
    if (!m_sourceModel->appendSource(source))
    {
        return false;
    }

    selectRow(row);
    return true;
}

bool CollectionSourcePage::replaceSelectedSource(const CollectionSource &source)
{
    const int row = selectedRow();
    return row >= 0 && m_sourceModel->replaceSource(row, source);
}

bool CollectionSourcePage::removeSelectedSource()
{
    const int row = selectedRow();
    if (row < 0)
    {
        return false;
    }

    if (!m_sourceModel->removeSource(row))
    {
        return false;
    }

    if (m_sourceModel->rowCount() > 0)
    {
        selectRow(qMin(row, m_sourceModel->rowCount() - 1));
    }
    else
    {
        updateActions();
    }
    return true;
}

bool CollectionSourcePage::moveSelectedSource(int delta)
{
    if (delta == 0)
    {
        return false;
    }

    const int row = selectedRow();
    const int next = row + delta;
    if (!m_sourceModel->moveSource(row, next))
    {
        return false;
    }

    selectRow(next);
    return true;
}

QString CollectionSourcePage::defaultKey() const
{
    return ui->defaultCombo->currentData().toString();
}

void CollectionSourcePage::setDefaultItems(const QList<DefaultItem> &items, const QString &currentKey)
{
    const QSignalBlocker blocker(ui->defaultCombo);
    ui->defaultCombo->clear();
    for (const DefaultItem &item : items)
    {
        ui->defaultCombo->addItem(item.text, item.key);
        if (!item.enabled)
        {
            ui->defaultCombo->setItemData(ui->defaultCombo->count() - 1, QVariant(0), Qt::UserRole - 1);
        }
    }

    setDefaultIndexForKey(currentKey);
}

void CollectionSourcePage::selectDefaultKey(const QString &key)
{
    const QSignalBlocker blocker(ui->defaultCombo);
    setDefaultIndexForKey(key);
}

void CollectionSourcePage::setDefaultIndexForKey(const QString &key)
{
    const int index = ui->defaultCombo->findData(key);
    ui->defaultCombo->setCurrentIndex(index >= 0 ? index : 0);
}

int CollectionSourcePage::selectedRow() const
{
    if (!ui->sourceView || !ui->sourceView->selectionModel())
    {
        return -1;
    }

    return ui->sourceView->selectionModel()->currentIndex().row();
}

void CollectionSourcePage::selectRow(int row)
{
    if (!ui->sourceView || row < 0 || row >= m_sourceModel->rowCount())
    {
        return;
    }

    ui->sourceView->selectRow(row);
    updateActions();
}

void CollectionSourcePage::setupSourceView()
{
    ui->sourceView->setModel(m_sourceModel);
    ui->sourceView->setItemDelegateForColumn(CollectionSourceModel::ColorColumn,
                                             new CollectionSourceColorDelegate(ui->sourceView));
    ui->sourceView->horizontalHeader()->setHighlightSections(false);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::ColorColumn,
                                                             QHeaderView::ResizeToContents);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::NameColumn,
                                                             QHeaderView::ResizeToContents);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::PathColumn, QHeaderView::Stretch);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::TypeColumn,
                                                             QHeaderView::ResizeToContents);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::ReadOnlyColumn,
                                                             QHeaderView::ResizeToContents);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::IgnoreAlarmsColumn,
                                                             QHeaderView::ResizeToContents);
    ui->sourceView->horizontalHeader()->setSectionResizeMode(CollectionSourceModel::StatusColumn,
                                                             QHeaderView::ResizeToContents);
    ui->sourceView->setColumnHidden(CollectionSourceModel::IgnoreAlarmsColumn, m_kind != CollectionKind::Calendar);
}

void CollectionSourcePage::setupActions()
{
    ui->buttonAdd->setDefaultAction(ui->actionAdd);
    ui->buttonEdit->setDefaultAction(ui->actionEdit);
    ui->buttonRemove->setDefaultAction(ui->actionRemove);
    ui->buttonMoveUp->setDefaultAction(ui->actionMoveUp);
    ui->buttonMoveDown->setDefaultAction(ui->actionMoveDown);
    ui->sourceEditorLayout->setColumnStretch(0, 1);
}

void CollectionSourcePage::connectSignals()
{
    connect(ui->defaultCombo, &QComboBox::currentIndexChanged, this, &CollectionSourcePage::defaultChanged);
    connect(ui->sourceView->selectionModel(),
            &QItemSelectionModel::selectionChanged,
            this,
            &CollectionSourcePage::updateActions);
    connect(ui->sourceView->selectionModel(),
            &QItemSelectionModel::currentChanged,
            this,
            &CollectionSourcePage::updateActions);
    connect(m_sourceModel, &QAbstractItemModel::rowsInserted, this, &CollectionSourcePage::updateActions);
    connect(m_sourceModel, &QAbstractItemModel::rowsRemoved, this, &CollectionSourcePage::updateActions);
    connect(m_sourceModel, &QAbstractItemModel::rowsMoved, this, &CollectionSourcePage::updateActions);
    connect(m_sourceModel, &QAbstractItemModel::modelReset, this, &CollectionSourcePage::updateActions);
    connect(ui->actionAdd, &QAction::triggered, this, &CollectionSourcePage::addSourceRequested);
    connect(ui->actionEdit, &QAction::triggered, this, &CollectionSourcePage::editSourceRequested);
    connect(ui->sourceView, &QTableView::activated, this, &CollectionSourcePage::editSourceRequested);
    connect(ui->actionRemove, &QAction::triggered, this, &CollectionSourcePage::removeSourceRequested);
    connect(ui->actionMoveUp, &QAction::triggered, this, [this]() { Q_EMIT moveSourceRequested(-1); });
    connect(ui->actionMoveDown, &QAction::triggered, this, [this]() { Q_EMIT moveSourceRequested(1); });

    connect(ui->sourceView, &QWidget::customContextMenuRequested, this, &CollectionSourcePage::showSourceContextMenu);
}

void CollectionSourcePage::showSourceContextMenu(const QPoint &pos)
{
    const QModelIndex index = ui->sourceView->indexAt(pos);
    if (index.isValid())
    {
        ui->sourceView->selectionModel()->setCurrentIndex(
            index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
    updateActions();

    QMenu menu(ui->sourceView);
    menu.addAction(ui->actionAdd);
    menu.addAction(ui->actionEdit);
    menu.addAction(ui->actionRemove);
    menu.addSeparator();
    menu.addAction(ui->actionMoveUp);
    menu.addAction(ui->actionMoveDown);
    menu.exec(ui->sourceView->viewport()->mapToGlobal(pos));
}

void CollectionSourcePage::updateActions()
{
    const int row = selectedRow();
    const int count = m_sourceModel ? m_sourceModel->rowCount() : 0;
    const bool hasSelection = row >= 0 && row < count;
    ui->actionEdit->setEnabled(hasSelection);
    ui->actionRemove->setEnabled(hasSelection);
    ui->actionMoveUp->setEnabled(hasSelection && row > 0);
    ui->actionMoveDown->setEnabled(hasSelection && row < count - 1);
}
