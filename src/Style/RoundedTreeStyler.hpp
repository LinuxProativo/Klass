/**
* @file RoundedTreeStyler.hpp
 * @brief Dedicated styler to apply a 1px border, 5px rounded corners, and styled branch lines to a QTreeView.
 */

#ifndef ROUNDED_TREE_STYLER_HPP
#define ROUNDED_TREE_STYLER_HPP

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QTreeView>

class RoundedTreeOverlay;

/**
 * @class RoundedTreeStyler
 * @brief Applies a 5px rounded frame, corner clipping, and styled branch lines to an individual QTreeView.
 */
class RoundedTreeStyler final : public QObject {
    Q_OBJECT

public:
    static RoundedTreeStyler *apply(QTreeView *tree, qreal radius = 5.0,
                                    const QColor &borderColor = QColor());

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit RoundedTreeStyler(QTreeView *tree, qreal radius, const QColor &borderColor);
    void updateOverlay();

    QPointer<QTreeView> m_tree;
    QPointer<RoundedTreeOverlay> m_overlay;
    qreal m_radius = 5.0;
    QColor m_borderColor;
    bool m_creatingOverlay = false;
};

#endif
