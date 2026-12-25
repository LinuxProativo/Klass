/**
 * @file TableView.cpp
 * @brief Implementation of the standardized custom TableView class.
 */

#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QKeyEvent>

#include <algorithm>

#include <TableView.hpp>

/**
 * @brief Constructs and initializes default table behaviors and styling.
 * @param parent Optional parent widget.
 */
TableView::TableView(QWidget *parent) : QTableView(parent) {
    this->horizontalHeader()->setStretchLastSection(true);
    this->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    this->verticalHeader()->setVerticalScrollMode(ScrollPerItem);
    this->verticalHeader()->setVisible(false);

    this->setContextMenuPolicy(Qt::CustomContextMenu);
    this->setEditTriggers(NoEditTriggers);
    this->setSelectionBehavior(SelectRows);
    this->setSelectionMode(ExtendedSelection);
    this->setFocusPolicy(Qt::StrongFocus);
    this->setSortingEnabled(true);

    TableStyler::apply(this);
}

/**
 * @brief Copies all visible columns of the selected rows to the system clipboard.
 */
void TableView::copySelectedRowsText() const {
    if (!this->selectionModel() || !this->model())
        return;

    QModelIndexList selectedRows = this->selectionModel()->selectedRows();
    if (selectedRows.isEmpty())
        return;

    std::ranges::sort(selectedRows, [](const QModelIndex &a, const QModelIndex &b) {
        return a.row() < b.row();
    });

    const int colCount = this->model()->columnCount();
    QStringList lines;
    lines.reserve(selectedRows.size());

    for (const QModelIndex &rowIndex: selectedRows) {
        QStringList cols;
        cols.reserve(colCount);
        for (int col = 0; col < colCount; ++col) {
            if (this->isColumnHidden(col))
                continue;
            if (const QString text = rowIndex.siblingAtColumn(col).data(Qt::DisplayRole).toString();
                !text.isEmpty()) {
                cols.append(text);
            }
        }
        if (!cols.isEmpty())
            lines.append(cols.join(u'\t'));
    }

    if (!lines.isEmpty())
        QApplication::clipboard()->setText(lines.join(u'\n'));
}

/**
 * @brief Handles Ctrl+C, Ctrl+A, and forwards arrow/navigation keys to QTableView.
 * @param event Key press event.
 */
void TableView::keyPressEvent(QKeyEvent *event) {
    if (event->matches(QKeySequence::Copy)) {
        copySelectedRowsText();
        event->accept();
        return;
    }

    if (event->matches(QKeySequence::SelectAll)) {
        selectAll();
        event->accept();
        return;
    }

    QTableView::keyPressEvent(event);
}

/**
 * @brief Temporarily freezes updates and signals to optimize bulk data operations.
 */
void TableView::block() {
    this->setUpdatesEnabled(false);
    this->blockSignals(true);

    if (this->selectionModel())
        this->selectionModel()->blockSignals(true);
}

/**
 * @brief Restores normal table operations and triggers a complete visual refresh.
 */
void TableView::ublock() {
    this->setUpdatesEnabled(true);
    this->blockSignals(false);

    if (this->selectionModel())
        this->selectionModel()->blockSignals(false);

    this->viewport()->update();
}
