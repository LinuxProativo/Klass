/**
 * @file Theme.hpp
 * @brief Header for custom application theme and adaptive tab styling.
 */

#ifndef THEME_HPP
#define THEME_HPP

#include <QApplication>
#include <QAbstractScrollArea>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QProxyStyle>
#include <QScrollBar>
#include <QStyleOptionSlider>
#include <QStyleOptionTabWidgetFrame>
#include <QTabBar>
#include <QTabWidget>
#include <limits>

/**
 * @class Theme
 * @brief Class responsible for managing and applying application-wide styles.
 */
class Theme : public QObject {
    Q_OBJECT

public:
    static void applyTheme();
};

/**
 * @class TabActiveStyle
 * @brief Custom proxy style to render an integrated outline and unified background for QTabWidget, QSplitter, and QScrollBar.
 */
class TabActiveStyle final : public QProxyStyle {
public:
    explicit TabActiveStyle(QStyle *baseStyle = nullptr) : QProxyStyle(baseStyle) {
    }

    /**
     * @brief Enables hover tracking on scrollbars without forcing WA_OpaquePaintEvent.
     */
    void polish(QWidget *widget) override {
        QProxyStyle::polish(widget);
        if (qobject_cast<QScrollBar *>(widget)) {
            widget->setAttribute(Qt::WA_Hover, true);
            widget->setAttribute(Qt::WA_OpaquePaintEvent, false);
            widget->setAutoFillBackground(false);
        }
    }

    /**
     * @brief Controla métricas críticas para neutralizar interferências de temas externos.
     */
    int pixelMetric(const PixelMetric metric, const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override {
        switch (metric) {
            case PM_TabBarTabOverlap:
                return 0;
            case PM_TabBarTabShiftHorizontal:
                return 0;
            case PM_TabBarTabShiftVertical:
                return 0;
            case PM_TabBarBaseOverlap:
                return 1;
            case PM_SplitterWidth:
                return 12;
            case PM_ScrollBarExtent:
                return 12;
            case PM_ScrollBarSliderMin:
                return 24;
            default:
                return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }

    /**
     * @brief Garante alinhamento exato do QTabBar com a moldura e recuo de 1px para o QWidget interno.
     */
    QRect subElementRect(const SubElement element, const QStyleOption *option,
                         const QWidget *widget) const override {
        if (element == SE_TabWidgetTabContents) {
            const QRect pane = QProxyStyle::subElementRect(SE_TabWidgetTabPane, option, widget);
            return pane.adjusted(1, 1, -1, -1);
        }

        if (element == SE_TabWidgetTabBar) {
            QRect barRect = QProxyStyle::subElementRect(element, option, widget);
            if (const auto *twf = qstyleoption_cast<const QStyleOptionTabWidgetFrame *>(option)) {
                if ((twf->shape == QTabBar::RoundedNorth || twf->shape == QTabBar::TriangularNorth) &&
                    twf->direction == Qt::LeftToRight &&
                    twf->leftCornerWidgetSize.width() <= 0 &&
                    styleHint(SH_TabBar_Alignment, option, widget) == Qt::AlignLeft) {
                    barRect.moveLeft(twf->rect.left());
                    if (barRect.right() > twf->rect.right()) {
                        barRect.setRight(twf->rect.right());
                    }
                }
            }
            return barRect;
        }

        return QProxyStyle::subElementRect(element, option, widget);
    }

    /**
     * @brief Computes arrow-less Breeze-style scrollbar subcontrol geometry.
     */
    QRect subControlRect(const ComplexControl control, const QStyleOptionComplex *option,
                         const SubControl subControl, const QWidget *widget) const override {
        if (control == CC_ScrollBar) {
            if (const auto *sb = qstyleoption_cast<const QStyleOptionSlider *>(option)) {
                if (subControl == SC_ScrollBarAddLine || subControl == SC_ScrollBarSubLine) {
                    return {};
                }

                const QRect rect = sb->rect;
                if (subControl == SC_ScrollBarGroove) {
                    return rect;
                }

                const bool horizontal = sb->orientation == Qt::Horizontal;
                const int maxlen = horizontal ? rect.width() : rect.height();
                const int slidermin = pixelMetric(PM_ScrollBarSliderMin, option, widget);

                int sliderlen = maxlen;
                if (sb->maximum > sb->minimum) {
                    const qint64 range = static_cast<qint64>(sb->maximum) - sb->minimum;
                    sliderlen = static_cast<int>(
                        (static_cast<qint64>(sb->pageStep) * maxlen) / (range + sb->pageStep));
                    if (sliderlen < slidermin || range > std::numeric_limits<int>::max() / 2) {
                        sliderlen = slidermin;
                    }
                    if (sliderlen > maxlen) {
                        sliderlen = maxlen;
                    }
                }

                const int avail = qMax(0, maxlen - sliderlen);
                const int sliderstart = sliderPositionFromValue(
                    sb->minimum, sb->maximum, sb->sliderPosition, avail, sb->upsideDown);

                if (subControl == SC_ScrollBarSlider) {
                    return horizontal
                               ? QRect(rect.x() + sliderstart, rect.y(), sliderlen, rect.height())
                               : QRect(rect.x(), rect.y() + sliderstart, rect.width(), sliderlen);
                }

                const QRect beforeRect = horizontal
                                             ? QRect(rect.x(), rect.y(), sliderstart, rect.height())
                                             : QRect(rect.x(), rect.y(), rect.width(), sliderstart);
                const QRect afterRect = horizontal
                                            ? QRect(rect.x() + sliderstart + sliderlen, rect.y(),
                                                    maxlen - sliderstart - sliderlen, rect.height())
                                            : QRect(rect.x(), rect.y() + sliderstart + sliderlen,
                                                    rect.width(), maxlen - sliderstart - sliderlen);

                if (subControl == SC_ScrollBarSubPage) {
                    return sb->upsideDown ? afterRect : beforeRect;
                }
                if (subControl == SC_ScrollBarAddPage) {
                    return sb->upsideDown ? beforeRect : afterRect;
                }
            }
        }
        return QProxyStyle::subControlRect(control, option, subControl, widget);
    }

    /**
     * @brief Cor de borda principal (aba ativa e contorno da janela).
     */
    static QColor resolveBorderColor(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return win.lightness() < 128
                   ? QColor(255, 255, 255, 70)
                   : QColor(0, 0, 0, 70);
    }

    /**
     * @brief Cor de borda discreta e estática para abas inativas e divisores.
     */
    static QColor resolveInactiveBorderColor(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return win.lightness() < 128
                   ? QColor(255, 255, 255, 22)
                   : QColor(0, 0, 0, 40);
    }

    /**
     * @brief Fundo estático e neutro para as abas inativas (sem brilho).
     */
    static QColor resolveInactiveBackground(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return (win.lightness() < 128)
                   ? QColor(0, 0, 0, 45)
                   : QColor(0, 0, 0, 8);
    }

    /**
     * @brief Resolves the exact opaque background behind a scrollbar or scroll-area corner.
     */
    static QColor resolveScrollBarBackground(const QPalette &fallbackPal, const QWidget *widget) {
        for (const QWidget *p = widget; p; p = p->parentWidget()) {
            if (const auto *area = qobject_cast<const QAbstractScrollArea *>(p)) {
                if (const QWidget *vp = area->viewport()) {
                    const QColor vpColor = vp->palette().color(vp->backgroundRole());
                    if (vpColor.isValid() && vpColor.alpha() == 255) {
                        return vpColor;
                    }
                }
                return area->palette().color(QPalette::Base);
            }
        }
        return fallbackPal.color(QPalette::Window);
    }

    /**
     * @brief Checks whether the scrollbar belongs to a container already framed by RoundedTableStyler or bordered RoundedTreeStyler.
     */
    static bool hasRoundedOverlayContainer(const QWidget *widget) {
        for (const QWidget *p = widget; p; p = p->parentWidget()) {
            if (const auto *area = qobject_cast<const QAbstractScrollArea *>(p)) {
                return area->findChild<QObject *>(QStringLiteral("__roundedTableStyler"),
                                                  Qt::FindDirectChildrenOnly) != nullptr ||
                       area->property("__hasRoundedBorderOverlay").toBool();
            }
        }
        return false;
    }

    /**
     * @brief Renderiza abas (ativas/inativas) e o divisor do QSplitter com precisão geométrica.
     */
    void drawControl(const ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override {
        if (element == CE_Splitter) {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);

            const QPalette &pal = widget ? widget->palette() : option->palette;
            const QColor winColor = pal.color(QPalette::Window);

            painter->fillRect(option->rect, winColor);
            painter->restore();
            return;
        }

        if (element == CE_TabBarTabLabel) {
            if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
                QStyleOptionTab opt = *tab;
                if (!(opt.state & State_Selected)) {
                    QColor txtColor = opt.palette.color(QPalette::WindowText);
                    txtColor.setAlpha(150);
                    opt.palette.setColor(QPalette::WindowText, txtColor);
                    opt.palette.setColor(QPalette::ButtonText, txtColor);
                }
                QProxyStyle::drawControl(element, &opt, painter, widget);
                return;
            }
        }

        if (element == CE_TabBarTabShape) {
            if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);

                const QPalette &pal = widget ? widget->palette() : option->palette;
                const QColor winColor = pal.color(QPalette::Window);
                const QColor borderColor = resolveBorderColor(pal);
                constexpr qreal radius = 5.0;
                bool isLastTab = tab->position == QStyleOptionTab::End || tab->position == QStyleOptionTab::OnlyOneTab;

                if (!isLastTab && widget) {
                    if (const auto *bar = qobject_cast<const QTabBar *>(widget)) {
                        if (bar->count() > 0 && bar->tabRect(bar->count() - 1) == tab->rect) {
                            isLastTab = true;
                        }
                    }
                }

                if (tab->state & State_Selected) {
                    const qreal left = tab->rect.left() + 0.5;
                    const qreal right = isLastTab ? tab->rect.right() + 0.5 : tab->rect.right() + 2.5;
                    const qreal top = tab->rect.top() + 0.5;
                    const qreal StrokeBottom = tab->rect.bottom();
                    const qreal fillBottom = tab->rect.bottom() + 0.5;

                    QPainterPath strokePath;
                    strokePath.moveTo(left, StrokeBottom);
                    strokePath.lineTo(left, top + radius);
                    strokePath.quadTo(left, top, left + radius, top);
                    strokePath.lineTo(right - radius, top);
                    strokePath.quadTo(right, top, right, top + radius);
                    strokePath.lineTo(right, StrokeBottom);

                    QPainterPath fillPath = strokePath;
                    fillPath.lineTo(right, fillBottom);
                    fillPath.lineTo(left, fillBottom);
                    fillPath.closeSubpath();
                    painter->fillPath(fillPath, winColor);

                    QPen pen(borderColor, 1.0);
                    pen.setCapStyle(Qt::FlatCap);
                    pen.setJoinStyle(Qt::RoundJoin);
                    painter->setPen(pen);
                    painter->strokePath(strokePath, pen);
                    painter->restore();
                    return;
                }

                const QColor inBg = resolveInactiveBackground(pal);
                const QColor inBorder = resolveInactiveBorderColor(pal);
                const qreal inLeft = tab->rect.left() + 0.5;
                const qreal inRight = isLastTab ? tab->rect.right() - 0.5 : tab->rect.right() + 0.5;
                const qreal inTop = tab->rect.top() + 2.5;
                const qreal inBottom = tab->rect.bottom() - 1.5;

                QPainterPath inPath;
                inPath.moveTo(inLeft, inBottom);
                inPath.lineTo(inLeft, inTop + radius);
                inPath.quadTo(inLeft, inTop, inLeft + radius, inTop);
                inPath.lineTo(inRight - radius, inTop);
                inPath.quadTo(inRight, inTop, inRight, inTop + radius);
                inPath.lineTo(inRight, inBottom);

                painter->fillPath(inPath, inBg);

                QPen inPen(inBorder, 1.0);
                inPen.setCapStyle(Qt::FlatCap);
                inPen.setJoinStyle(Qt::RoundJoin);
                painter->strokePath(inPath, inPen);
                painter->restore();
                return;
            }
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    /**
     * @brief Renders Breeze-style pill scrollbars globally (vertical and horizontal).
     */
    void drawComplexControl(const ComplexControl control, const QStyleOptionComplex *option,
                            QPainter *painter, const QWidget *widget) const override {
        if (control == CC_ScrollBar) {
            if (const auto *sb = qstyleoption_cast<const QStyleOptionSlider *>(option)) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);
                painter->setPen(Qt::NoPen);

                const QPalette &pal = widget ? widget->palette() : option->palette;
                const QColor winColor = pal.color(QPalette::Window);
                const QColor bgColor = resolveScrollBarBackground(pal, widget);
                const QColor borderColor = resolveBorderColor(pal);
                const bool horizontal = sb->orientation == Qt::Horizontal;
                const bool inRoundedContainer = hasRoundedOverlayContainer(widget);

                if (!horizontal) {
                    if (inRoundedContainer) {
                        painter->fillRect(sb->rect, bgColor);

                        const QRectF r(sb->rect);
                        QPen borderPen(borderColor, 1.0);
                        borderPen.setCapStyle(Qt::FlatCap);
                        painter->setPen(borderPen);
                        painter->drawLine(QLineF(r.left() + 0.5, r.top(), r.left() + 0.5, r.bottom()));
                        painter->setPen(Qt::NoPen);
                    } else {
                        painter->fillRect(sb->rect, winColor);

                        const QRectF r = QRectF(sb->rect).adjusted(0.0, 1.0, -1.0, -1.0);
                        if (r.width() > 0.0 && r.height() > 0.0) {
                            const qreal left = r.left();
                            const qreal right = r.right();
                            const qreal top = r.top();
                            const qreal bottom = r.bottom();
                            const qreal radius = qMin<qreal>(5.0, qMin(r.width(), r.height()) * 0.5);

                            QPainterPath fillPath;
                            fillPath.moveTo(left, top);
                            fillPath.lineTo(right - radius, top);
                            fillPath.quadTo(right, top, right, top + radius);
                            fillPath.lineTo(right, bottom - radius);
                            fillPath.quadTo(right, bottom, right - radius, bottom);
                            fillPath.lineTo(left, bottom);
                            fillPath.closeSubpath();

                            painter->fillPath(fillPath, bgColor);

                            QPen borderPen(borderColor, 1.0);
                            borderPen.setCapStyle(Qt::FlatCap);
                            painter->setPen(borderPen);
                            painter->drawLine(QLineF(left + 0.5, top, left + 0.5, bottom));
                            painter->setPen(Qt::NoPen);
                        }
                    }
                } else {
                    if (inRoundedContainer) {
                        painter->fillRect(sb->rect, bgColor);

                        const QRectF r(sb->rect);
                        QPen borderPen(borderColor, 1.0);
                        borderPen.setCapStyle(Qt::FlatCap);
                        painter->setPen(borderPen);
                        painter->drawLine(QLineF(r.left(), r.top() + 0.5, r.right(), r.top() + 0.5));
                        painter->setPen(Qt::NoPen);
                    } else {
                        painter->fillRect(sb->rect, winColor);

                        const QRectF r = QRectF(sb->rect).adjusted(1.0, 0.0, -1.0, -1.0);
                        if (r.width() > 0.0 && r.height() > 0.0) {
                            const qreal left = r.left();
                            const qreal right = r.right();
                            const qreal top = r.top();
                            const qreal bottom = r.bottom();
                            const qreal radius = qMin<qreal>(5.0, qMin(r.width(), r.height()) * 0.5);

                            QPainterPath fillPath;
                            fillPath.moveTo(left, top);
                            fillPath.lineTo(right, top);
                            fillPath.lineTo(right, bottom - radius);
                            fillPath.quadTo(right, bottom, right - radius, bottom);
                            fillPath.lineTo(left + radius, bottom);
                            fillPath.quadTo(left, bottom, left, bottom - radius);
                            fillPath.closeSubpath();

                            painter->fillPath(fillPath, bgColor);

                            QPen borderPen(borderColor, 1.0);
                            borderPen.setCapStyle(Qt::FlatCap);
                            painter->setPen(borderPen);
                            painter->drawLine(QLineF(left, top + 0.5, right, top + 0.5));
                            painter->setPen(Qt::NoPen);
                        }
                    }
                }

                const bool isDark = bgColor.lightness() < 128;
                const bool enabled = sb->state & State_Enabled;
                const bool barHovered = enabled && (sb->state & State_MouseOver);
                const bool sliderHovered = barHovered && (sb->activeSubControls & SC_ScrollBarSlider);
                const bool sliderSunken = enabled && (sb->state & State_Sunken) &&
                                          (sb->activeSubControls & SC_ScrollBarSlider);

                if (enabled && sb->maximum > sb->minimum) {
                    const QRectF groove = subControlRect(CC_ScrollBar, sb, SC_ScrollBarGroove, widget);
                    const QRectF trackRect = horizontal
                                                 ? groove.adjusted(3.0, 4.0, -3.0, -3.0)
                                                 : groove.adjusted(3.0, 3.0, -4.0, -3.0);
                    if (trackRect.width() > 0.0 && trackRect.height() > 0.0) {
                        const qreal trackRadius = qMin(trackRect.width(), trackRect.height()) * 0.5;
                        const int trackAlpha = (barHovered || sliderSunken)
                                                   ? (isDark ? 24 : 22)
                                                   : (isDark ? 12 : 10);
                        const QColor trackColor = isDark
                                                      ? QColor(255, 255, 255, trackAlpha)
                                                      : QColor(0, 0, 0, trackAlpha);
                        painter->setBrush(trackColor);
                        painter->drawRoundedRect(trackRect, trackRadius, trackRadius);
                    }

                    const QRectF slider = subControlRect(CC_ScrollBar, sb, SC_ScrollBarSlider, widget);
                    const qreal sideInset = (sliderHovered || sliderSunken) ? 2.5 : 3.5;
                    const QRectF handleRect = horizontal
                                                  ? slider.adjusted(3.0, sideInset + 0.5, -3.0, -(sideInset - 0.5))
                                                  : slider.adjusted(sideInset, 3.0, -(sideInset + 1.0), -3.0);

                    if (handleRect.width() > 0.0 && handleRect.height() > 0.0) {
                        QColor handleColor;
                        if (sliderSunken) {
                            handleColor = pal.color(QPalette::Highlight);
                        } else if (sliderHovered) {
                            handleColor = pal.color(QPalette::Highlight);
                            handleColor.setAlpha(210);
                        } else {
                            handleColor = isDark
                                              ? QColor(255, 255, 255, 80)
                                              : QColor(0, 0, 0, 75);
                        }

                        const qreal handleRadius = qMin(handleRect.width(), handleRect.height()) * 0.5;
                        painter->setBrush(handleColor);
                        painter->drawRoundedRect(handleRect, handleRadius, handleRadius);
                    }
                }

                painter->restore();
                return;
            }
        }
        QProxyStyle::drawComplexControl(control, option, painter, widget);
    }

    /**
     * @brief Renderiza a moldura do QTabWidget perfeitamente alinhada com as abas.
     */
    void drawPrimitive(const PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override {
        if (element == PE_PanelScrollAreaCorner) {
            painter->save();
            const QPalette &pal = widget ? widget->palette() : option->palette;
            const QColor bgColor = resolveScrollBarBackground(pal, widget);
            const QColor borderColor = resolveBorderColor(pal);
            painter->fillRect(option->rect, bgColor);

            const QRectF r(option->rect);
            QPen borderPen(borderColor, 1.0);
            borderPen.setCapStyle(Qt::FlatCap);
            painter->setPen(borderPen);
            painter->drawLine(QLineF(r.left() + 0.5, r.top(), r.left() + 0.5, r.bottom()));
            painter->drawLine(QLineF(r.left(), r.top() + 0.5, r.right(), r.top() + 0.5));

            painter->restore();
            return;
        }

        if (element == PE_FrameTabWidget) {
            if (const auto *tabFrame = qstyleoption_cast<const QStyleOptionTabWidgetFrame *>(option)) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);

                const QPalette &pal = widget ? widget->palette() : option->palette;
                const QColor winColor = pal.color(QPalette::Window);
                const QColor borderColor = resolveBorderColor(pal);

                const QRectF frameRect(tabFrame->rect);
                const qreal left = frameRect.left() + 0.5;
                const qreal right = frameRect.right() - 0.5;
                const qreal top = frameRect.top() - 0.5;
                const qreal bottom = frameRect.bottom() - 0.5;
                const qreal radius = qMin<qreal>(5.0, qMin(frameRect.width(), frameRect.height()) * 0.5);

                bool roundTopLeft = true;
                bool roundTopRight = true;
                bool isLastSelTab = false;

                if (const auto *tabWidget = qobject_cast<const QTabWidget *>(widget)) {
                    if (tabWidget->count() > 0 && tabWidget->currentIndex() == tabWidget->count() - 1) {
                        isLastSelTab = true;
                    }
                    if (const QTabBar *bar = tabWidget->tabBar(); bar && bar->count() > 0) {
                        const QPoint barPos = bar->pos();
                        const QRect firstTab = bar->tabRect(0).translated(barPos);
                        const QRect lastTab = bar->tabRect(bar->count() - 1).translated(barPos);
                        if (firstTab.left() < tabFrame->rect.left() + radius) {
                            roundTopLeft = false;
                        }
                        if (lastTab.right() > tabFrame->rect.right() - radius) {
                            roundTopRight = false;
                        }
                    }
                }

                const QRect selTab = tabFrame->selectedTabRect;
                const bool hasSelTab = selTab.isValid() && !selTab.isEmpty();
                const qreal selLeft = hasSelTab ? selTab.left() + 0.5 : 0.0;
                const qreal selRight = hasSelTab
                                           ? (isLastSelTab ? static_cast<qreal>(selTab.right()) : selTab.right() + 2.5)
                                           : 0.0;

                if (hasSelTab) {
                    if (selLeft < left + radius)
                        roundTopLeft = false;
                    if (selRight > right - radius)
                        roundTopRight = false;
                }

                QPainterPath fillPath;
                if (roundTopLeft) {
                    fillPath.moveTo(left, top + radius);
                    fillPath.quadTo(left, top, left + radius, top);
                } else {
                    fillPath.moveTo(left, top);
                }

                if (roundTopRight) {
                    fillPath.lineTo(right - radius, top);
                    fillPath.quadTo(right, top, right, top + radius);
                } else {
                    fillPath.lineTo(right, top);
                }

                fillPath.lineTo(right, bottom - radius);
                fillPath.quadTo(right, bottom, right - radius, bottom);
                fillPath.lineTo(left + radius, bottom);
                fillPath.quadTo(left, bottom, left, bottom - radius);
                fillPath.closeSubpath();

                painter->fillPath(fillPath, winColor);

                QPen pen(borderColor, 1.0);
                pen.setCapStyle(Qt::FlatCap);
                pen.setJoinStyle(Qt::MiterJoin);
                painter->setPen(pen);

                QPainterPath strokePath;
                if (hasSelTab) {
                    if (selRight < right) {
                        strokePath.moveTo(selRight, top);
                        if (roundTopRight) {
                            strokePath.lineTo(right - radius, top);
                            strokePath.quadTo(right, top, right, top + radius);
                        } else {
                            strokePath.lineTo(right, top);
                        }
                    } else {
                        strokePath.moveTo(right, top);
                    }

                    strokePath.lineTo(right, bottom - radius);
                    strokePath.quadTo(right, bottom, right - radius, bottom);
                    strokePath.lineTo(left + radius, bottom);
                    strokePath.quadTo(left, bottom, left, bottom - radius);

                    if (roundTopLeft) {
                        strokePath.lineTo(left, top + radius);
                        strokePath.quadTo(left, top, left + radius, top);
                        if (selLeft > left + radius) {
                            strokePath.lineTo(selLeft, top);
                        }
                    } else {
                        strokePath.lineTo(left, top);
                        if (selLeft > left) {
                            strokePath.lineTo(selLeft, top);
                        }
                    }
                } else {
                    strokePath = fillPath;
                }

                painter->strokePath(strokePath, pen);
                painter->restore();
                return;
            }
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

#endif
