/**
 * @file TreeWidget.cpp
 * @brief Implementation of TreeWidget adapted to QTreeView with keyboard navigation and clipboard support.
 */

#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>

#include <TreeStyler.hpp>
#include <TreeWidget.hpp>

/**
 * @brief Constructs a TreeWidget instance based on QTreeView.
 * @param parent The parent widget, or nullptr if none.
 */
TreeWidget::TreeWidget(QWidget *parent) : QTreeView(parent) {
    this->setBackgroundRole(QPalette::Base);
    this->setAutoFillBackground(true);
    this->viewport()->setBackgroundRole(QPalette::Base);
    this->viewport()->setAutoFillBackground(true);
    this->setFocusPolicy(Qt::StrongFocus);
    this->setRootIsDecorated(true);
    this->setUniformRowHeights(true);
    this->setSelectionMode(ExtendedSelection);
    this->setContextMenuPolicy(Qt::CustomContextMenu);
    this->header()->setStretchLastSection(true);

    TreeStyler::apply(this);
    connect(this, &QTreeView::customContextMenuRequested, this, &TreeWidget::showContextMenu);
}

/**
 * @brief Displays the context menu at the requested position.
 * @param pos The local position where the menu should appear.
 */
void TreeWidget::showContextMenu(const QPoint &pos) {
    QMenu contextMenu(this);
    const bool hasSelection = this->selectionModel() && this->selectionModel()->hasSelection();
    const bool hasItems = this->model() && this->model()->rowCount() > 0;

    const QIcon copyIcon = QIcon::fromTheme(
        QStringLiteral("edit-copy"), this->style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    QAction *copyAction = contextMenu.addAction(copyIcon, tr("Copy"));
    copyAction->setShortcut(QKeySequence::Copy);
    copyAction->setEnabled(hasSelection);
    connect(copyAction, &QAction::triggered, this, &TreeWidget::copySelectedItemsText);

    contextMenu.addSeparator();

    const QIcon selectAllIcon = QIcon::fromTheme(
        QStringLiteral("edit-select-all"), this->style()->standardIcon(QStyle::SP_FileDialogListView));
    QAction *selectAllAction = contextMenu.addAction(selectAllIcon, tr("Select All"));
    selectAllAction->setShortcut(QKeySequence::SelectAll);
    selectAllAction->setEnabled(hasItems);
    connect(selectAllAction, &QAction::triggered, this, &QTreeView::selectAll);

    contextMenu.exec(this->viewport()->mapToGlobal(pos));
}

/**
 * @brief Copies the selected items text to the system clipboard.
 */
void TreeWidget::copySelectedItemsText() const {
    if (!this->selectionModel())
        return;

    const QModelIndexList selectedRows = this->selectionModel()->selectedRows();
    if (selectedRows.isEmpty())
        return;

    QStringList textList;
    textList.reserve(selectedRows.size());

    for (const QModelIndex &index: selectedRows)
        textList.append(index.data(Qt::DisplayRole).toString());

    QApplication::clipboard()->setText(textList.join(u'\n'));
}

/**
 * @brief Handles key press events for copy, select all, and emits clicked() when Up/Down navigation changes row.
 * @param event Event for pressed key.
 */
void TreeWidget::keyPressEvent(QKeyEvent *event) {
    if (event->matches(QKeySequence::Copy)) {
        copySelectedItemsText();
        event->accept();
        return;
    }

    if (event->matches(QKeySequence::SelectAll)) {
        selectAll();
        event->accept();
        return;
    }

    const QModelIndex before = currentIndex();
    QTreeView::keyPressEvent(event);

    if (const QModelIndex after = currentIndex(); after.isValid() && after != before) {
        if (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down ||
            event->key() == Qt::Key_PageUp || event->key() == Qt::Key_PageDown ||
            event->key() == Qt::Key_Home || event->key() == Qt::Key_End) {
            emit clicked(after);
        }
    }
}
