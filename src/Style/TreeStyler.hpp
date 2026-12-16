/**
 * @file TreeStyler.hpp
 * @brief Dedicated styler to apply a 1px border, 5px rounded corners, inner padding, unified headers, and styled branch lines to a QTreeView.
 */

#ifndef TREE_STYLER_HPP
#define TREE_STYLER_HPP

#include <QColor>
#include <QPointer>

#include <TreeItemDelegate.hpp>
#include <TreeOverlay.hpp>

/**
 * @class TreeStyler
 * @brief Applies a 5px rounded frame, corner clipping, inner item padding, unified header styling, and branch lines to a QTreeView.
 */
class TreeStyler final : public QObject {
    Q_OBJECT

public:
    static TreeStyler *apply(QTreeView *tree, qreal radius = 5.0, int padding = 6,
                             const QColor &borderColor = QColor());

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit TreeStyler(QTreeView *tree, qreal radius, int padding, const QColor &borderColor);

    void applySelectionPalette();

    void updateOverlay();

    QColor borderColor{};
    QPointer<QTreeView> tree{};
    QPointer<TreeOverlay> overlay{};
    QPointer<TreeItemDelegate> delegate{};
    qreal radius = 5.0;
    int padding = 6;
    bool creatingOverlay = false;
    bool updatingPalette = false;
};

#endif
