/**
 * @file TreeBranchStyle.cpp
 * @brief Implementation of TreeBranchStyle.
 */

#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QStyleOption>
#include <QTreeView>

#include "TreeBranchStyle.hpp"

/**
 * @brief Constructs the branch proxy style wrapping the existing tree style.
 * @param baseStyle Underlying QStyle to delegate non-branch drawing to.
 * @param parent Optional QObject parent for lifetime management.
 */
TreeBranchStyle::TreeBranchStyle(QStyle *baseStyle, QObject *parent) : QProxyStyle(baseStyle) {
    setParent(parent);
}

/**
 * @brief Draws crisp 1px branch lines and open-backed chevron indicators for QTreeView items.
 * @param element Style primitive element identifier.
 * @param option Style option containing branch state flags and geometry.
 * @param painter Painter used for rendering.
 * @param widget Target QTreeView widget.
 */
void TreeBranchStyle::drawPrimitive(const PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                                    const QWidget *widget) const {
    if (element == PE_IndicatorBranch && option) {
        const bool isItem = option->state & State_Item;
        const bool hasChildren = option->state & State_Children;

        const auto *tree = qobject_cast<const QTreeView *>(widget);
        const int hOffset = (tree && tree->header()) ? tree->header()->offset() : 0;
        const int logicalLeft = option->rect.left() + hOffset;
        const bool isRootColumn = logicalLeft <= 0;

        painter->save();

        const QPalette &pal = widget ? widget->palette() : option->palette;
        const int centerX = option->rect.left() + 8;
        const int centerY = option->rect.top() + option->rect.height() / 2;

        QColor lineColor = pal.color(QPalette::Text);
        lineColor.setAlpha(55);

        if (isItem && !isRootColumn) {
            painter->setRenderHint(QPainter::Antialiasing, false);
            painter->setPen(QPen(lineColor, 1, Qt::SolidLine));

            painter->drawLine(centerX, centerY, option->rect.right(), centerY);
            if (option->state & State_Sibling) {
                painter->drawLine(centerX, option->rect.top(), centerX, option->rect.bottom());
            } else {
                painter->drawLine(centerX, option->rect.top(), centerX, centerY);
            }
        } else if (!isItem && !isRootColumn && (option->state & State_Sibling)) {
            painter->setRenderHint(QPainter::Antialiasing, false);
            painter->setPen(QPen(lineColor, 1, Qt::SolidLine));
            painter->drawLine(centerX, option->rect.top(), centerX, option->rect.bottom());
        }

        if (isItem && hasChildren) {
            painter->setRenderHint(QPainter::Antialiasing, true);

            const qreal cx = centerX + 0.5;
            const qreal cy = centerY + 0.5;

            if (!isRootColumn) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(pal.color(QPalette::Base));
                painter->drawEllipse(QPointF(cx, cy), 6.0, 6.0);
            }

            QPainterPath chevron;
            if (option->state & State_Open) {
                chevron.moveTo(cx - 3.5, cy - 1.75);
                chevron.lineTo(cx, cy + 2.0);
                chevron.lineTo(cx + 3.5, cy - 1.75);
            } else {
                chevron.moveTo(cx - 1.75, cy - 3.5);
                chevron.lineTo(cx + 2.0, cy);
                chevron.lineTo(cx - 1.75, cy + 3.5);
            }

            QColor arrowColor = pal.color(QPalette::Text);
            arrowColor.setAlpha(190);
            const QPen arrowPen(arrowColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(arrowPen);
            painter->drawPath(chevron);
        }

        painter->restore();
        return;
    }

    QProxyStyle::drawPrimitive(element, option, painter, widget);
}
