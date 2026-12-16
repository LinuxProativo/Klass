/**
 * @file TreeBranchStyle.cpp
 * @brief Implementation of TreeBranchStyle.
 */

#include <QApplication>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QStyleOption>
#include <QTreeView>

#include "TreeBranchStyle.hpp"

/**
 * @brief Constructs a non-owning branch style wrapper around an existing QStyle.
 * @param baseStyle Underlying QStyle to forward all non-branch operations to.
 * @param parent Optional QObject parent for lifetime management.
 */
TreeBranchStyle::TreeBranchStyle(QStyle *baseStyle, QObject *parent) : QStyle(), base(baseStyle) {
    setParent(parent);
}

/**
 * @brief Returns the underlying style used for forwarding, falling back to QApplication::style().
 * @return Valid QStyle pointer or nullptr during application teardown.
 */
QStyle *TreeBranchStyle::baseStyle() const {
    if (base && base != this)
        return base;

    QStyle *appStyle = QApplication::style();
    return appStyle != this ? appStyle : nullptr;
}

/**
 * @brief Draws the item background with 50% transparent selection highlight.
 * @param option Style option containing state flags, palette, and geometry.
 * @param painter Painter used for rendering.
 * @param widget Target widget.
 */
void TreeBranchStyle::drawItemBackground(const QStyleOption *option, QPainter *painter, const QWidget *widget) const {
    painter->save();

    const auto *vopt = qstyleoption_cast<const QStyleOptionViewItem *>(option);
    if (vopt && vopt->backgroundBrush.style() != Qt::NoBrush)
        painter->fillRect(option->rect, vopt->backgroundBrush);

    if (option->state & State_MouseOver) {
        if (const QStyle *s = baseStyle()) {
            QStyleOptionViewItem hoverOpt = vopt ? *vopt : QStyleOptionViewItem();
            if (!vopt)
                static_cast<QStyleOption &>(hoverOpt) = *option;
            hoverOpt.state &= ~State_Selected;
            hoverOpt.backgroundBrush = Qt::NoBrush;
            s->drawPrimitive(PE_PanelItemViewItem, &hoverOpt, painter, widget);
        }
    }

    const QPalette::ColorGroup cg = !(option->state & State_Enabled)
                                        ? QPalette::Disabled
                                        : option->state & State_Active
                                              ? QPalette::Active
                                              : QPalette::Inactive;
    QColor selColor = option->palette.color(cg, QPalette::Highlight);
    selColor.setAlpha(cg == QPalette::Active ? 100 : qMin(selColor.alpha(), 100));
    painter->fillRect(option->rect, selColor);

    painter->restore();
}

/**
 * @brief Forwards widget polishing to the underlying style.
 */
void TreeBranchStyle::polish(QWidget *widget) {
    if (QStyle *s = baseStyle())
        s->polish(widget);
}

/**
 * @brief Forwards widget unpolishing to the underlying style.
 */
void TreeBranchStyle::unpolish(QWidget *widget) {
    if (QStyle *s = baseStyle())
        s->unpolish(widget);
}

/**
 * @brief Forwards application polishing to the underlying style.
 */
void TreeBranchStyle::polish(QApplication *application) {
    if (QStyle *s = baseStyle())
        s->polish(application);
}

/**
 * @brief Forwards application unpolishing to the underlying style.
 */
void TreeBranchStyle::unpolish(QApplication *application) {
    if (QStyle *s = baseStyle())
        s->unpolish(application);
}

/**
 * @brief Forwards palette polishing to the underlying style.
 */
void TreeBranchStyle::polish(QPalette &palette) {
    if (QStyle *s = baseStyle())
        s->polish(palette);
}

/**
 * @brief Forwards item text rectangle computation to the underlying style.
 */
QRect TreeBranchStyle::itemTextRect(const QFontMetrics &fm, const QRect &r, const int flags,
                                    const bool enabled, const QString &text) const {
    if (const QStyle *s = baseStyle())
        return s->itemTextRect(fm, r, flags, enabled, text);
    return {};
}

/**
 * @brief Forwards item pixmap rectangle computation to the underlying style.
 */
QRect TreeBranchStyle::itemPixmapRect(const QRect &r, const int flags, const QPixmap &pixmap) const {
    if (const QStyle *s = baseStyle())
        return s->itemPixmapRect(r, flags, pixmap);
    return {};
}

/**
 * @brief Forwards item text drawing to the underlying style.
 */
void TreeBranchStyle::drawItemText(QPainter *painter, const QRect &rect, const int flags, const QPalette &pal,
                                   const bool enabled, const QString &text,
                                   const QPalette::ColorRole textRole) const {
    if (const QStyle *s = baseStyle())
        s->drawItemText(painter, rect, flags, pal, enabled, text, textRole);
}

/**
 * @brief Forwards item pixmap drawing to the underlying style.
 */
void TreeBranchStyle::drawItemPixmap(QPainter *painter, const QRect &rect, const int alignment,
                                     const QPixmap &pixmap) const {
    if (const QStyle *s = baseStyle())
        s->drawItemPixmap(painter, rect, alignment, pixmap);
}

/**
 * @brief Forwards standard palette retrieval to the underlying style.
 */
QPalette TreeBranchStyle::standardPalette() const {
    if (const QStyle *s = baseStyle())
        return s->standardPalette();
    return QStyle::standardPalette();
}

/**
 * @brief Draws crisp 1px branch lines, open-backed chevron indicators, translucent selection, and header sort arrows.
 * @param element Style primitive element identifier.
 * @param option Style option containing branch or header state flags and geometry.
 * @param painter Painter used for rendering.
 * @param widget Target widget.
 */
void TreeBranchStyle::drawPrimitive(const PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                                    const QWidget *widget) const {
    if (element == PE_PanelItemViewItem && option) {
        if (option->state & State_Selected) {
            drawItemBackground(option, painter, widget);
        } else if (const QStyle *s = baseStyle()) {
            s->drawPrimitive(element, option, painter, widget);
        }
        return;
    }

    if (element == PE_IndicatorBranch && option) {
        const bool isItem = option->state & State_Item;
        const bool hasChildren = option->state & State_Children;

        const auto *tree = qobject_cast<const QTreeView *>(widget);
        const int hOffset = (tree && tree->header()) ? tree->header()->offset() : 0;
        const int logicalLeft = option->rect.left() + hOffset;
        const bool isRootColumn = logicalLeft <= 0;

        painter->save();

        const QPalette &pal = widget ? widget->palette() : option->palette;
        const int centerX = option->rect.left() + (isRootColumn ? 11 : 8);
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

    if (element == PE_IndicatorHeaderArrow && option) {
        const auto *hdr = qstyleoption_cast<const QStyleOptionHeader *>(option);
        const bool sortUp = hdr
                                ? hdr->sortIndicator == QStyleOptionHeader::SortUp
                                : (option->state & State_UpArrow);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const QPalette &pal = widget ? widget->palette() : option->palette;
        const QRectF r(option->rect);
        const qreal cx = r.center().x();
        const qreal cy = r.center().y();

        QPainterPath chevron;
        if (sortUp) {
            chevron.moveTo(cx - 3.5, cy + 1.75);
            chevron.lineTo(cx, cy - 2.0);
            chevron.lineTo(cx + 3.5, cy + 1.75);
        } else {
            chevron.moveTo(cx - 3.5, cy - 1.75);
            chevron.lineTo(cx, cy + 2.0);
            chevron.lineTo(cx + 3.5, cy - 1.75);
        }

        QColor arrowColor = pal.color(QPalette::Text);
        arrowColor.setAlpha(190);
        const QPen arrowPen(arrowColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter->setBrush(Qt::NoBrush);
        painter->setPen(arrowPen);
        painter->drawPath(chevron);
        painter->restore();
        return;
    }

    if (const QStyle *s = baseStyle())
        s->drawPrimitive(element, option, painter, widget);
}

/**
 * @brief Renders unified QHeaderView sections, labels, empty header area, sort indicators, and selected item panels.
 */
void TreeBranchStyle::drawControl(const ControlElement element, const QStyleOption *option, QPainter *painter,
                                  const QWidget *widget) const {
    if (element == CE_ItemViewItem && option) {
        if (const auto *vopt = qstyleoption_cast<const QStyleOptionViewItem *>(option);
            vopt && (vopt->state & State_Selected)) {
            drawItemBackground(vopt, painter, widget);

            QStyleOptionViewItem contentOpt(*vopt);
            contentOpt.state &= ~(State_Selected | State_MouseOver);
            contentOpt.backgroundBrush = Qt::NoBrush;
            if (const QStyle *s = baseStyle())
                s->drawControl(element, &contentOpt, painter, widget);
        } else if (const QStyle *s = baseStyle()) {
            s->drawControl(element, option, painter, widget);
        }
        return;
    }

    if (element == CE_Header) {
        if (const auto *hdr = qstyleoption_cast<const QStyleOptionHeader *>(option);
            hdr && hdr->orientation == Qt::Horizontal) {
            drawControl(CE_HeaderSection, hdr, painter, widget);

            QStyleOptionHeader labelOpt = *hdr;
            labelOpt.rect = subElementRect(SE_HeaderLabel, hdr, widget);
            drawControl(CE_HeaderLabel, &labelOpt, painter, widget);

            if (hdr->sortIndicator != QStyleOptionHeader::None) {
                QStyleOptionHeader arrowOpt = *hdr;
                arrowOpt.rect = subElementRect(SE_HeaderArrow, hdr, widget);
                drawPrimitive(PE_IndicatorHeaderArrow, &arrowOpt, painter, widget);
            }
            return;
        }
    }

    if (element == CE_HeaderSection || element == CE_HeaderEmptyArea) {
        const auto *hdr = qstyleoption_cast<const QStyleOptionHeader *>(option);
        if (!hdr || hdr->orientation == Qt::Horizontal) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, false);

            const QPalette &pal = widget ? widget->palette() : option->palette;
            const QColor baseColor = pal.color(QPalette::Base);
            const bool isDark = baseColor.lightness() < 128;

            painter->fillRect(option->rect, baseColor);

            QColor tintColor;
            if (element == CE_HeaderSection && option->state & State_Enabled && option->state & State_Sunken) {
                tintColor = isDark ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 22);
            } else if (element == CE_HeaderSection && option->state & State_Enabled && option->state &
                       State_MouseOver) {
                tintColor = isDark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 14);
            } else {
                tintColor = isDark ? QColor(255, 255, 255, 12) : QColor(0, 0, 0, 8);
            }
            painter->fillRect(option->rect, tintColor);

            const QColor bottomBorder = isDark ? QColor(255, 255, 255, 50) : QColor(0, 0, 0, 45);
            painter->setPen(QPen(bottomBorder, 1));
            painter->drawLine(option->rect.left(), option->rect.bottom(),
                              option->rect.right(), option->rect.bottom());

            if (element == CE_HeaderSection && hdr) {
                bool atOuterEdge = false;
                if (const auto *headerView = qobject_cast<const QHeaderView *>(widget)) {
                    atOuterEdge = hdr->direction == Qt::RightToLeft
                                      ? hdr->rect.left() <= headerView->rect().left() + 1
                                      : hdr->rect.right() >= headerView->rect().right() - 1;
                } else {
                    atOuterEdge = hdr->position == QStyleOptionHeader::End ||
                                  hdr->position == QStyleOptionHeader::OnlyOneSection;
                }

                if (!atOuterEdge) {
                    const QColor sepColor = isDark ? QColor(255, 255, 255, 35) : QColor(0, 0, 0, 30);
                    painter->setPen(QPen(sepColor, 1));
                    const int x = hdr->direction == Qt::RightToLeft ? hdr->rect.left() : hdr->rect.right();
                    painter->drawLine(x, hdr->rect.top(), x, hdr->rect.bottom() - 1);
                }
            }

            painter->restore();
            return;
        }
    }

    if (element == CE_HeaderLabel) {
        if (const auto *hdr = qstyleoption_cast<const QStyleOptionHeader *>(option);
            hdr && hdr->orientation == Qt::Horizontal) {
            if (const QStyle *s = baseStyle()) {
                QStyleOptionHeader labelOpt = *hdr;
                const QPalette &pal = widget ? widget->palette() : hdr->palette;
                const QColor txtColor = pal.color(QPalette::Text);
                labelOpt.palette.setColor(QPalette::ButtonText, txtColor);
                labelOpt.palette.setColor(QPalette::WindowText, txtColor);
                s->drawControl(CE_HeaderLabel, &labelOpt, painter, widget);
                return;
            }
        }
    }

    if (const QStyle *s = baseStyle())
        s->drawControl(element, option, painter, widget);
}

/**
 * @brief Adjusts header label rectangle with horizontal padding and forwards other sub-elements to baseStyle.
 */
QRect TreeBranchStyle::subElementRect(const SubElement subElement, const QStyleOption *option,
                                      const QWidget *widget) const {
    QRect r = baseStyle() ? baseStyle()->subElementRect(subElement, option, widget) : QRect{};

    if (subElement == SE_HeaderLabel) {
        if (const auto *hdr = qstyleoption_cast<const QStyleOptionHeader *>(option);
            hdr && hdr->orientation == Qt::Horizontal) {
            if (!r.isValid())
                r = hdr->rect;
            if (constexpr int headerHPadding = 6; r.width() > headerHPadding * 2)
                r.adjust(headerHPadding, 0, -headerHPadding, 0);
        }
    }

    return r;
}

/**
 * @brief Forwards complex control rendering to the underlying style.
 */
void TreeBranchStyle::drawComplexControl(const ComplexControl cc, const QStyleOptionComplex *opt, QPainter *p,
                                         const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        s->drawComplexControl(cc, opt, p, widget);
}

/**
 * @brief Forwards complex control hit-testing to the underlying style.
 */
QStyle::SubControl TreeBranchStyle::hitTestComplexControl(const ComplexControl cc, const QStyleOptionComplex *opt,
                                                          const QPoint &pt, const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->hitTestComplexControl(cc, opt, pt, widget);
    return SC_None;
}

/**
 * @brief Forwards complex control sub-rectangle computation to the underlying style.
 */
QRect TreeBranchStyle::subControlRect(const ComplexControl cc, const QStyleOptionComplex *opt,
                                      const SubControl sc, const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->subControlRect(cc, opt, sc, widget);
    return {};
}

/**
 * @brief Forwards pixel metric queries to the underlying style.
 */
int TreeBranchStyle::pixelMetric(const PixelMetric metric, const QStyleOption *option,
                                 const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->pixelMetric(metric, option, widget);
    return 0;
}

/**
 * @brief Ensures horizontal header sections have comfortable horizontal and vertical breathing room.
 */
QSize TreeBranchStyle::sizeFromContents(const ContentsType ct, const QStyleOption *opt,
                                        const QSize &contentsSize, const QWidget *w) const {
    QSize s = contentsSize;
    if (const QStyle *sBase = baseStyle())
        s = sBase->sizeFromContents(ct, opt, contentsSize, w);

    if (ct == CT_HeaderSection) {
        if (const auto *hdr = qstyleoption_cast<const QStyleOptionHeader *>(opt);
            hdr && hdr->orientation == Qt::Horizontal) {
            constexpr int headerHPadding = 6;
            s.rwidth() += headerHPadding * 2;
            s.setHeight(qMax(s.height(), hdr->fontMetrics.height() + 10));
        }
    }

    return s;
}

/**
 * @brief Forwards style hint queries to the underlying style.
 */
int TreeBranchStyle::styleHint(const StyleHint stylehint, const QStyleOption *opt, const QWidget *widget,
                               QStyleHintReturn *returnData) const {
    if (const QStyle *s = baseStyle())
        return s->styleHint(stylehint, opt, widget, returnData);
    return 0;
}

/**
 * @brief Forwards standard pixmap retrieval to the underlying style.
 */
QPixmap TreeBranchStyle::standardPixmap(const StandardPixmap standardPixmap, const QStyleOption *opt,
                                        const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->standardPixmap(standardPixmap, opt, widget);
    return {};
}

/**
 * @brief Forwards standard icon retrieval to the underlying style.
 */
QIcon TreeBranchStyle::standardIcon(const StandardPixmap standardIcon, const QStyleOption *option,
                                    const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->standardIcon(standardIcon, option, widget);
    return {};
}

/**
 * @brief Forwards generated icon pixmap creation to the underlying style.
 */
QPixmap TreeBranchStyle::generatedIconPixmap(const QIcon::Mode iconMode, const QPixmap &pixmap,
                                             const QStyleOption *opt) const {
    if (const QStyle *s = baseStyle())
        return s->generatedIconPixmap(iconMode, pixmap, opt);
    return pixmap;
}

/**
 * @brief Forwards layout spacing calculation to the underlying style.
 */
int TreeBranchStyle::layoutSpacing(const QSizePolicy::ControlType control1,
                                   const QSizePolicy::ControlType control2, const Qt::Orientation orientation,
                                   const QStyleOption *option, const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->layoutSpacing(control1, control2, orientation, option, widget);
    return 0;
}
