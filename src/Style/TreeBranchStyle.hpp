/**
 * @file TreeBranchStyle.hpp
 * @brief Proxy style for rendering crisp 1px branch lines and open-backed chevron arrows in QTreeView.
 */

#ifndef TREE_BRANCH_STYLE_HPP
#define TREE_BRANCH_STYLE_HPP

#include <QProxyStyle>

/**
 * @class TreeBranchStyle
 * @brief Proxy style that renders custom tree branch connecting lines and open-backed chevron indicators.
 */
class TreeBranchStyle final : public QProxyStyle {
    Q_OBJECT

public:
    explicit TreeBranchStyle(QStyle *baseStyle, QObject *parent = nullptr);

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override;
};

#endif