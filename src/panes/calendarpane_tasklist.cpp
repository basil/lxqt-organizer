#include "calendarpane.h"
#include "ui_calendarpane.h"

#include "tasklistmodel.h"

#include <QAbstractItemView>
#include <QFrame>
#include <QHeaderView>
#include <QIcon>
#include <QItemSelectionModel>
#include <QMenu>
#include <QSortFilterProxyModel>
#include <QTableView>


void CalendarPane::setupTaskList()
{
    m_taskListModel = new TaskListModel(this);
    m_proxyModelTasks = new QSortFilterProxyModel(this);
    m_proxyModelTasks->setSourceModel(m_taskListModel);
    m_proxyModelTasks->setSortRole(Qt::UserRole);
    ui->listViewDay->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed |
                                     QAbstractItemView::SelectedClicked);
    ui->listViewDay->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->listViewDay->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->listViewDay->setAlternatingRowColors(false);
    ui->listViewDay->setTextElideMode(Qt::ElideRight);
    ui->listViewDay->setShowGrid(false);
    ui->listViewDay->setFrameShape(QFrame::NoFrame);
    ui->listViewDay->verticalHeader()->setVisible(false);
    ui->listViewDay->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 12);
    ui->listViewDay->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->listViewDay->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->listViewDay->setModel(m_proxyModelTasks);
    ui->listViewDay->setSortingEnabled(false);

    QHeaderView *agendaHeader = ui->listViewDay->horizontalHeader();
    agendaHeader->setVisible(false);
    agendaHeader->setHighlightSections(false);
    agendaHeader->setSectionsClickable(false);
    agendaHeader->setStretchLastSection(false);
    agendaHeader->setSectionResizeMode(QHeaderView::Fixed);
    agendaHeader->setSectionResizeMode(0, QHeaderView::Fixed);
    agendaHeader->setSectionResizeMode(1, QHeaderView::Stretch);
    agendaHeader->setSectionResizeMode(2, QHeaderView::Fixed);
    ui->listViewDay->setColumnWidth(0, 38);
    ui->listViewDay->setColumnWidth(2, 28);

    connect(ui->listViewDay->selectionModel(),
            &QItemSelectionModel::currentChanged,
            this,
            [this](const QModelIndex &current) {
                if (current.isValid())
                {
                    ui->dayTimeline->clearSelection();
                }
                Q_EMIT selectionChanged();
                Q_EMIT capabilitiesChanged();
            });
    connect(ui->listViewDay, &QTableView::doubleClicked, this, [this](const QModelIndex &) {
        editTask(selectedTaskSnapshot());
    });
    connect(m_taskListModel, &TaskListModel::taskCompletionChanged, this, [this](int row, TaskSnapshot task) {
        Q_EMIT taskCompletionSaveRequested(row, task);
    });
    connect(m_taskListModel, &TaskListModel::taskTitleChanged, this, [this](int row, TaskSnapshot task) {
        Q_EMIT taskCompletionSaveRequested(row, task);
    });
    ui->listViewDay->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->listViewDay, &QTableView::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex index = ui->listViewDay->indexAt(pos);
        if (index.isValid())
        {
            ui->listViewDay->setCurrentIndex(index);
            ui->dayTimeline->clearSelection();
            Q_EMIT selectionChanged();
            Q_EMIT capabilitiesChanged();
        }

        QMenu menu(this);
        QAction *newAction = menu.addAction(QIcon::fromTheme(QStringLiteral("view-calendar-tasks")), tr("New Task"));
        menu.addSeparator();
        QAction *editAction = menu.addAction(tr("Edit Task"));
        const bool taskCompleted =
            index.isValid() && index.siblingAtColumn(0).data(Qt::CheckStateRole).toInt() == Qt::Checked;
        QAction *completedAction =
            menu.addAction(taskCompleted ? tr("Mark as Not Completed") : tr("Mark as Completed"));
        menu.addSeparator();
        QAction *deleteAction = menu.addAction(QIcon::fromTheme(QStringLiteral("edit-delete")), tr("Delete Task"));
        editAction->setEnabled(index.isValid());
        completedAction->setEnabled(index.isValid());
        deleteAction->setEnabled(index.isValid());

        QAction *selectedAction = menu.exec(ui->listViewDay->viewport()->mapToGlobal(pos));
        if (selectedAction == newAction)
        {
            newTask();
        }
        else if (selectedAction == editAction && index.isValid())
        {
            editTask(selectedTaskSnapshot());
        }
        else if (selectedAction == completedAction && index.isValid())
        {
            const QModelIndex sourceIndex = m_proxyModelTasks->mapToSource(index);
            m_taskListModel->setData(m_taskListModel->index(sourceIndex.row(), 0),
                                     taskCompleted ? Qt::Unchecked : Qt::Checked,
                                     Qt::CheckStateRole);
        }
        else if (selectedAction == deleteAction && index.isValid())
        {
            deleteSelectedTaskWithPrompt();
        }
    });
}
