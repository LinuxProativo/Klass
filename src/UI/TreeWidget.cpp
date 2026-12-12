/**
 * @file TreeWidget.cpp
 * @brief Implementation of TreeWidget adapted to QTreeView with custom rendering and clipboard support.
 */

#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QPen>

#include <RoundedTreeStyler.hpp>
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
    this->setFocusPolicy(Qt::NoFocus);
    this->setRootIsDecorated(true);
    this->setUniformRowHeights(true);
    this->setSelectionMode(ExtendedSelection);
    this->setContextMenuPolicy(Qt::CustomContextMenu);
    this->header()->setStretchLastSection(true);

    RoundedTreeStyler::applyWithBorder(this);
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
 * @brief Draws custom branch lines for hierarchical tree items.
 * @param painter The painter used for rendering the branches.
 * @param rect The bounding rectangle for drawing the branches.
 * @param index The model index of the item being drawn.
 */
void TreeWidget::drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const {
    const bool isRoot = !index.parent().isValid();
    const bool hasChildren = this->model() && this->model()->hasChildren(index);

    if (isRoot && hasChildren) {
        QTreeView::drawBranches(painter, rect, index);
        return;
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const int indent = this->indentation();
    const int centerX = rect.left() + rect.width() - indent + 8;
    const int centerY = rect.top() + rect.height() / 2;
    const bool hasNextSibling = index.sibling(index.row() + 1, 0).isValid();

    QColor lineColor = this->palette().color(QPalette::Text);
    lineColor.setAlpha(50);
    painter->setPen(QPen(lineColor, 1, Qt::SolidLine));

    painter->drawLine(centerX, centerY, rect.right(), centerY);
    if (hasNextSibling) {
        painter->drawLine(centerX, rect.top(), centerX, rect.bottom());
    } else {
        painter->drawLine(centerX, rect.top(), centerX, centerY);
    }

    QModelIndex ancestor = index.parent();
    int depth = 1;

    while (ancestor.isValid() && ancestor.parent().isValid()) {
        const int ancestorX = centerX - depth * indent;
        if (ancestor.sibling(ancestor.row() + 1, 0).isValid())
            painter->drawLine(ancestorX, rect.top(), ancestorX, rect.bottom());
        ancestor = ancestor.parent();
        depth++;
    }

    if (!isRoot && hasChildren) {
        QColor arrowColor = this->palette().color(QPalette::Text);
        arrowColor.setAlpha(180);
        painter->setPen(Qt::NoPen);
        painter->setBrush(arrowColor);

        constexpr int arrowSize = 4;
        QPolygonF arrow;

        if (this->isExpanded(index)) {
            arrow << QPointF(centerX - arrowSize, centerY - arrowSize / 2.0)
                    << QPointF(centerX + arrowSize, centerY - arrowSize / 2.0)
                    << QPointF(centerX, centerY + arrowSize);
        } else {
            arrow << QPointF(centerX - arrowSize / 2.0, centerY - arrowSize)
                    << QPointF(centerX + arrowSize, centerY)
                    << QPointF(centerX - arrowSize / 2.0, centerY + arrowSize);
        }

        painter->setBrush(this->palette().color(QPalette::Base));
        painter->drawEllipse(QPointF(centerX, centerY), arrowSize + 2, arrowSize + 2);
        painter->setBrush(arrowColor);
        painter->drawPolygon(arrow);
    }

    painter->restore();
}

/**
 * @brief Handles key press events to support copying selected items.
 * @param event Event for pressed key.
 */
void TreeWidget::keyPressEvent(QKeyEvent *event) {
    if (event->matches(QKeySequence::Copy)) {
        copySelectedItemsText();
        event->accept();
        return;
    }

    QTreeView::keyPressEvent(event);
}
