/**
 * @file Theme.hpp
 * @brief Header for custom application theme and adaptive tab styling.
 */

#ifndef THEME_HPP
#define THEME_HPP

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QProxyStyle>
#include <QStyleOptionTabWidgetFrame>
#include <QTabBar>
#include <QTabWidget>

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
 * @brief Custom proxy style to render an integrated outline and unified background for QTabWidget and QSplitter.
 */
class TabActiveStyle final : public QProxyStyle {
public:
    explicit TabActiveStyle(QStyle *baseStyle = nullptr) : QProxyStyle(baseStyle) {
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
     * @brief Cor de borda principal (aba ativa e contorno da janela).
     */
    static QColor resolveBorderColor(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return (win.lightness() < 128)
                   ? QColor(255, 255, 255, 70)
                   : QColor(0, 0, 0, 70);
    }

    /**
     * @brief Cor de borda discreta e estática para abas inativas e divisores.
     */
    static QColor resolveInactiveBorderColor(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return (win.lightness() < 128)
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
     * @brief Renderiza a moldura do QTabWidget perfeitamente alinhada com as abas.
     */
    void drawPrimitive(const PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override {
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
