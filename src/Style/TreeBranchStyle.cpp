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
            hoverOpt.state &= ~(State_Selected | State_HasFocus);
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
 * @param widget Target widget to polish.
 */
void TreeBranchStyle::polish(QWidget *widget) {
    if (QStyle *s = baseStyle())
        s->polish(widget);
}

/**
 * @brief Forwards widget unpolishing to the underlying style.
 * @param widget Target widget to unpolish.
 */
void TreeBranchStyle::unpolish(QWidget *widget) {
    if (QStyle *s = baseStyle())
        s->unpolish(widget);
}

/**
 * @brief Forwards application polishing to the underlying style.
 * @param application Application instance to polish.
 */
void TreeBranchStyle::polish(QApplication *application) {
    if (QStyle *s = baseStyle())
        s->polish(application);
}

/**
 * @brief Forwards application unpolishing to the underlying style.
 * @param application Application instance to unpolish.
 */
void TreeBranchStyle::unpolish(QApplication *application) {
    if (QStyle *s = baseStyle())
        s->unpolish(application);
}

/**
 * @brief Forwards palette polishing to the underlying style.
 * @param palette Palette reference to polish.
 */
void TreeBranchStyle::polish(QPalette &palette) {
    if (QStyle *s = baseStyle())
        s->polish(palette);
}

/**
 * @brief Forwards item text rectangle computation to the underlying style.
 * @param fm Font metrics used to measure the text.
 * @param r Bounding rectangle available for the text.
 * @param flags Alignment and text wrapping flags.
 * @param enabled Whether the item is enabled.
 * @param text Text string to measure.
 * @return Computed bounding rectangle for the text.
 */
QRect TreeBranchStyle::itemTextRect(const QFontMetrics &fm, const QRect &r, const int flags,
                                    const bool enabled, const QString &text) const {
    if (const QStyle *s = baseStyle())
        return s->itemTextRect(fm, r, flags, enabled, text);
    return {};
}

/**
 * @brief Forwards item pixmap rectangle computation to the underlying style.
 * @param r Bounding rectangle available for the pixmap.
 * @param flags Alignment flags.
 * @param pixmap Pixmap to measure.
 * @return Computed bounding rectangle for the pixmap.
 */
QRect TreeBranchStyle::itemPixmapRect(const QRect &r, const int flags, const QPixmap &pixmap) const {
    if (const QStyle *s = baseStyle())
        return s->itemPixmapRect(r, flags, pixmap);
    return {};
}

/**
 * @brief Forwards item text drawing to the underlying style.
 * @param painter Painter used for rendering.
 * @param rect Target bounding rectangle.
 * @param flags Alignment and text flags.
 * @param pal Palette used for text color lookup.
 * @param enabled Whether the item is enabled.
 * @param text Text string to draw.
 * @param textRole Palette color role for the text.
 */
void TreeBranchStyle::drawItemText(QPainter *painter, const QRect &rect, const int flags, const QPalette &pal,
                                   const bool enabled, const QString &text,
                                   const QPalette::ColorRole textRole) const {
    if (const QStyle *s = baseStyle())
        s->drawItemText(painter, rect, flags, pal, enabled, text, textRole);
}

/**
 * @brief Forwards item pixmap drawing to the underlying style.
 * @param painter Painter used for rendering.
 * @param rect Target bounding rectangle.
 * @param alignment Alignment flags inside @p rect.
 * @param pixmap Pixmap to draw.
 */
void TreeBranchStyle::drawItemPixmap(QPainter *painter, const QRect &rect, const int alignment,
                                     const QPixmap &pixmap) const {
    if (const QStyle *s = baseStyle())
        s->drawItemPixmap(painter, rect, alignment, pixmap);
}

/**
 * @brief Forwards standard palette retrieval to the underlying style.
 * @return Standard palette provided by the underlying style.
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
    if (element == PE_FrameFocusRect)
        return;

    if (element == PE_PanelItemViewItem && option) {
        if (option->state & State_Selected) {
            drawItemBackground(option, painter, widget);
        } else if (const QStyle *s = baseStyle()) {
            if (const auto *vopt = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
                QStyleOptionViewItem cleanOpt(*vopt);
                cleanOpt.state &= ~State_HasFocus;
                s->drawPrimitive(element, &cleanOpt, painter, widget);
            } else {
                QStyleOption cleanOpt(*option);
                cleanOpt.state &= ~State_HasFocus;
                s->drawPrimitive(element, &cleanOpt, painter, widget);
            }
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
 * @param element Control element identifier.
 * @param option Style option parameters.
 * @param painter Painter used for rendering.
 * @param widget Target widget.
 */
void TreeBranchStyle::drawControl(const ControlElement element, const QStyleOption *option, QPainter *painter,
                                  const QWidget *widget) const {
    if (element == CE_ItemViewItem && option) {
        if (const auto *vopt = qstyleoption_cast<const QStyleOptionViewItem *>(option)) {
            QStyleOptionViewItem contentOpt(*vopt);
            if (vopt->state & State_Selected) {
                drawItemBackground(vopt, painter, widget);
                contentOpt.state &= ~(State_Selected | State_MouseOver | State_HasFocus);
                contentOpt.backgroundBrush = Qt::NoBrush;
            } else {
                contentOpt.state &= ~State_HasFocus;
            }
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
 * @param subElement Sub-element identifier.
 * @param option Style option parameters.
 * @param widget Target widget.
 * @return Calculated sub-element rectangle.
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
 * @param cc Complex control identifier.
 * @param opt Style option parameters.
 * @param p Painter used for rendering.
 * @param widget Target widget.
 */
void TreeBranchStyle::drawComplexControl(const ComplexControl cc, const QStyleOptionComplex *opt, QPainter *p,
                                         const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        s->drawComplexControl(cc, opt, p, widget);
}

/**
 * @brief Forwards complex control hit-testing to the underlying style.
 * @param cc Complex control identifier.
 * @param opt Style option parameters.
 * @param pt Hit-test coordinates in widget space.
 * @param widget Target widget.
 * @return Sub-control under @p pt, or SC_None.
 */
QStyle::SubControl TreeBranchStyle::hitTestComplexControl(const ComplexControl cc, const QStyleOptionComplex *opt,
                                                          const QPoint &pt, const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->hitTestComplexControl(cc, opt, pt, widget);
    return SC_None;
}

/**
 * @brief Forwards complex control sub-rectangle computation to the underlying style.
 * @param cc Complex control identifier.
 * @param opt Style option parameters.
 * @param sc Sub-control identifier.
 * @param widget Target widget.
 * @return Bounding rectangle of the requested sub-control.
 */
QRect TreeBranchStyle::subControlRect(const ComplexControl cc, const QStyleOptionComplex *opt,
                                      const SubControl sc, const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->subControlRect(cc, opt, sc, widget);
    return {};
}

/**
 * @brief Forwards pixel metric queries to the underlying style.
 * @param metric Pixel metric identifier.
 * @param option Optional style option parameters.
 * @param widget Target widget.
 * @return Metric size in pixels.
 */
int TreeBranchStyle::pixelMetric(const PixelMetric metric, const QStyleOption *option,
                                 const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->pixelMetric(metric, option, widget);
    return 0;
}

/**
 * @brief Ensures horizontal header sections have comfortable horizontal and vertical breathing room.
 * @param ct Contents type being queried.
 * @param opt Style option parameters.
 * @param contentsSize Base content size.
 * @param w Target widget.
 * @return Adjusted content size.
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
 * @param stylehint Style hint identifier.
 * @param opt Optional style option parameters.
 * @param widget Target widget.
 * @param returnData Optional output structure populated by the style.
 * @return Resolved hint value.
 */
int TreeBranchStyle::styleHint(const StyleHint stylehint, const QStyleOption *opt, const QWidget *widget,
                               QStyleHintReturn *returnData) const {
    if (const QStyle *s = baseStyle())
        return s->styleHint(stylehint, opt, widget, returnData);
    return 0;
}

/**
 * @brief Forwards standard pixmap retrieval to the underlying style.
 * @param standardPixmap Standard pixmap identifier.
 * @param opt Optional style option parameters.
 * @param widget Target widget.
 * @return Resolved QPixmap.
 */
QPixmap TreeBranchStyle::standardPixmap(const StandardPixmap standardPixmap, const QStyleOption *opt,
                                        const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->standardPixmap(standardPixmap, opt, widget);
    return {};
}

/**
 * @brief Forwards standard icon retrieval to the underlying style.
 * @param standardIcon Standard icon identifier.
 * @param option Optional style option parameters.
 * @param widget Target widget.
 * @return Resolved QIcon.
 */
QIcon TreeBranchStyle::standardIcon(const StandardPixmap standardIcon, const QStyleOption *option,
                                    const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->standardIcon(standardIcon, option, widget);
    return {};
}

/**
 * @brief Forwards generated icon pixmap creation to the underlying style.
 * @param iconMode Target icon mode (normal, disabled, active, selected).
 * @param pixmap Source pixmap to transform.
 * @param opt Style option parameters.
 * @return Transformed QPixmap for the requested mode.
 */
QPixmap TreeBranchStyle::generatedIconPixmap(const QIcon::Mode iconMode, const QPixmap &pixmap,
                                             const QStyleOption *opt) const {
    if (const QStyle *s = baseStyle())
        return s->generatedIconPixmap(iconMode, pixmap, opt);
    return pixmap;
}

/**
 * @brief Forwards layout spacing calculation to the underlying style.
 * @param control1 First control type.
 * @param control2 Second control type.
 * @param orientation Layout orientation (horizontal or vertical).
 * @param option Optional style option parameters.
 * @param widget Target widget.
 * @return Spacing between controls in pixels.
 */
int TreeBranchStyle::layoutSpacing(const QSizePolicy::ControlType control1,
                                   const QSizePolicy::ControlType control2, const Qt::Orientation orientation,
                                   const QStyleOption *option, const QWidget *widget) const {
    if (const QStyle *s = baseStyle())
        return s->layoutSpacing(control1, control2, orientation, option, widget);
    return 0;
}
