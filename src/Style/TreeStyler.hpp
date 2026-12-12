/**
 * @file TreeStyler.hpp
 * @brief Dedicated styler to apply a 1px border, 5px rounded corners, and styled branch lines to a QTreeView.
 */

#ifndef TREE_STYLER_HPP
#define TREE_STYLER_HPP

#include <QColor>
#include <QPointer>
#include <QTreeView>

#include <TreeOverlay.hpp>

/**
 * @class TreeStyler
 * @brief Applies a 5px rounded frame, corner clipping, and styled branch lines to an individual QTreeView.
 */
class TreeStyler final : public QObject {
    Q_OBJECT

public:
    static TreeStyler *apply(QTreeView *tree, qreal radius = 5.0, const QColor &borderColor = QColor());

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit TreeStyler(QTreeView *tree, qreal radius, const QColor &borderColor);

    void updateOverlay();

    QColor borderColor{};
    QPointer<QTreeView> tree{};
    QPointer<TreeOverlay> overlay{};
    qreal radius = 5.0;
    bool creatingOverlay = false;
};

#endif
