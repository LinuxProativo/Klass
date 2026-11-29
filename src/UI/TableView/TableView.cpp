/**
 * @file TableView.cpp
 * @brief Implementation of the standardized custom TableView class.
 */

#include <QHeaderView>
#include <QPainter>

#include <TableView.hpp>

/**
 * @brief Constructs and initializes default table behaviors.
 * @param parent Optional parent widget.
 */
TableView::TableView(QWidget *parent) : QTableView(parent) {
    this->setAttribute(Qt::WA_StaticContents);
    this->setAttribute(Qt::WA_OpaquePaintEvent);
    this->setAttribute(Qt::WA_NoSystemBackground);
    this->viewport()->setAttribute(Qt::WA_Hover, false);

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
    this->setCornerButtonEnabled(false);
    this->setShowGrid(false);
}

/**
 * @brief Sets whether horizontal grid lines should be drawn and triggers a viewport update.
 * @param show True to render horizontal lines, false to hide them.
 */
void TableView::setShowHorizontalGrid(const bool show) {
    if (showHorizontalGrid != show) {
        showHorizontalGrid = show;
        this->viewport()->update();
    }
}

/**
 * @brief Renders custom horizontal grid lines if the feature is active.
 * @param event The paint event.
 */
void TableView::paintEvent(QPaintEvent *event) {
    QTableView::paintEvent(event);

    if (!showHorizontalGrid || !model() || model()->rowCount() == 0)
        return;

    QPainter painter(viewport());
    QColor gridColor = palette().color(QPalette::Text);
    gridColor.setAlpha(20);
    painter.setPen(gridColor);

    const int tableWidth = viewport()->width();
    const int viewportHeight = viewport()->height();
    const int totalRows = model()->rowCount();

    int visualRow = verticalHeader()->visualIndexAt(0);
    if (visualRow < 0)
        visualRow = 0;

    while (visualRow < totalRows) {
        const int logicalRow = verticalHeader()->logicalIndex(visualRow);
        const int y = rowViewportPosition(logicalRow) + rowHeight(logicalRow) - 1;

        if (y >= 0)
            painter.drawLine(0, y, tableWidth, y);

        if (y >= viewportHeight)
            break;

        ++visualRow;
    }
}

/**
 * @brief Temporarily freezes updates and signals to optimize bulk data operations.
 */
void TableView::block() {
    savedGridState = showHorizontalGrid;
    showHorizontalGrid = false;

    this->setAttribute(Qt::WA_Hover, false);
    this->setUpdatesEnabled(false);
    this->blockSignals(true);

    if (this->selectionModel())
        this->selectionModel()->blockSignals(true);
}

/**
 * @brief Restores normal table operations and triggers a complete visual refresh.
 */
void TableView::ublock() {
    showHorizontalGrid = savedGridState;

    this->setAttribute(Qt::WA_Hover, true);
    this->setUpdatesEnabled(true);
    this->blockSignals(false);

    if (this->selectionModel())
        this->selectionModel()->blockSignals(false);

    this->viewport()->update();
}
