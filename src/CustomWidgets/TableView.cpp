/**
 * @file TableView.cpp
 * @brief Implementation of the standardized custom TableView class.
 */

#include <QHeaderView>

#include <TableStyler.hpp>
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
    this->setFocusPolicy(Qt::NoFocus);

    this->setSortingEnabled(true);

    TableStyler::apply(this);
}

/**
 * @brief Sets whether horizontal grid lines should be drawn via TableStyler.
 * @param show True to render horizontal lines, false to hide them.
 */
void TableView::setShowHorizontalGrid(const bool show) {
    TableStyler::setHorizontalGrid(this, show);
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
