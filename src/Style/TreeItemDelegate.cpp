/**
 * @file TreeItemDelegate.cpp
 * @brief Implementation of TreeItemDelegate for inner QTreeView item padding.
 */

#include <QApplication>

#include <TreeItemDelegate.hpp>

/**
 * @brief Constructs a TreeItemDelegate bound to a target QTreeView.
 * @param tree Target QTreeView instance used to inspect root decoration state.
 * @param padding Horizontal item margin in pixels.
 * @param parent Optional QObject parent for lifetime management.
 */
TreeItemDelegate::TreeItemDelegate(QTreeView *tree, const int padding, QObject *parent)
    : QStyledItemDelegate(parent), m_tree(tree), m_padding(qMax(0, padding)) {}

/**
 * @brief Renders full-width row selection/hover and offsets item content inward by the configured padding.
 * @param painter Painter used to draw the item.
 * @param option Style options for the item being rendered.
 * @param index Model index identifying the item.
 */
void TreeItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

    QStyleOptionViewItem contentOpt = opt;
    if (opt.state & QStyle::State_Selected &&
        opt.palette.color(QPalette::Active, QPalette::Highlight).alpha() >= 128) {
        contentOpt.palette.setColor(QPalette::Text, opt.palette.color(QPalette::HighlightedText));
    }
    contentOpt.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus);
    contentOpt.backgroundBrush = Qt::NoBrush;

    const bool isFirstCol = index.column() == 0;
    const int leftPad = isFirstCol ? (m_tree && !m_tree->rootIsDecorated() ? m_padding : 2) : 0;
    contentOpt.rect = opt.rect.adjusted(leftPad, 0, -m_padding, 0);

    style->drawControl(QStyle::CE_ItemViewItem, &contentOpt, painter, contentOpt.widget);
}

/**
 * @brief Returns item size hint expanded to account for horizontal and vertical padding.
 * @param option Style options for the item.
 * @param index Model index identifying the item.
 * @return Padded item size hint.
 */
QSize TreeItemDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const {
    QSize sz = QStyledItemDelegate::sizeHint(option, index);
    const bool isFirstCol = index.column() == 0;
    const int leftPad = isFirstCol ? (m_tree && !m_tree->rootIsDecorated() ? m_padding : 2) : 0;
    sz.rwidth() += leftPad + m_padding;
    sz.rheight() += 4;
    return sz;
}