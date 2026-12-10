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
 * @brief Custom proxy style to render an integrated outline and unified background for QTabWidget.
 */
class TabActiveStyle final : public QProxyStyle {
public:
    explicit TabActiveStyle(QStyle *baseStyle = nullptr) : QProxyStyle(baseStyle) {}

    /**
     * @brief Eliminates gaps between adjacent tabs by standardizing tab overlap metric.
     * @param metric The metric to query.
     * @param option Style options.
     * @param widget Associated widget.
     * @return Pixel value for the requested metric.
     */
    int pixelMetric(const PixelMetric metric, const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override {
        if (metric == PM_TabBarTabOverlap)
            return 0;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }

    /**
     * @brief Computes an adaptive border color for both light and dark themes across Qt5 and Qt6.
     * @param palette The active palette used to evaluate background luminance.
     * @return QColor Solid white in light themes, luminous translucent white in dark themes.
     */
    static QColor resolveBorderColor(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return (win.lightness() < 128)
            ? QColor(255, 255, 255, 70) // Tema escuro (branco luminoso suave)
            : QColor(255, 255, 255);     // Tema claro (branco puro)
    }

    /**
     * @brief Renders the active tab shape, closing lateral gaps and normalizing geometry.
     * @param element The control element to render.
     * @param option Style options containing geometry and state.
     * @param painter The QPainter instance.
     * @param widget The widget being painted.
     */
    void drawControl(const ControlElement element, const QStyleOption *option,
                     QPainter *painter, const QWidget *widget) const override {
        if (element == CE_TabBarTabShape) {
            if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
                if (!(tab->state & State_Selected)) {
                    QProxyStyle::drawControl(element, option, painter, widget);
                    return;
                }

                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);

                const QPalette &pal = widget ? widget->palette() : option->palette;
                const QColor winColor = pal.color(QPalette::Window);
                const QColor borderColor = resolveBorderColor(pal);

                constexpr qreal radius = 3.5;

                // Identifica se a aba atual é a primeira da barra
                const bool isFirstTab = (tab->position == QStyleOptionTab::Beginning ||
                                         tab->position == QStyleOptionTab::OnlyOneTab ||
                                         tab->rect.left() <= 4);

                // Identifica se a aba atual é a última da barra
                bool isLastTab = (tab->position == QStyleOptionTab::End ||
                                  tab->position == QStyleOptionTab::OnlyOneTab);
                if (!isLastTab && widget) {
                    if (const auto *bar = qobject_cast<const QTabBar *>(widget)) {
                        if (bar->count() > 0 && bar->tabRect(bar->count() - 1) == tab->rect) {
                            isLastTab = true;
                        }
                    }
                }

                const qreal left = tab->rect.left() + 0.5;
                // As intermediárias avançam +2.0px para fechar o vão; a última recua 2px para não vazar
                const qreal right = isLastTab ? static_cast<qreal>(tab->rect.right()) : (tab->rect.right() + 2.0);
                const qreal top = tab->rect.top() + 0.5;

                // Na primeira aba, desce 1 pixel para fechar a quina.
                // Nas outras abas, mantém rente à base para NÃO vazar para baixo.
                const qreal leftStrokeBottom = isFirstTab ? (tab->rect.bottom() + 0.5) : tab->rect.bottom();
                const qreal rightStrokeBottom = tab->rect.bottom();
                const qreal fillBottom = tab->rect.bottom() + 1.0;

                // Caminho com descida controlada exclusivamente no lado esquerdo da primeira aba
                QPainterPath strokePath;
                strokePath.moveTo(left, leftStrokeBottom);
                strokePath.lineTo(left, top + radius);
                strokePath.quadTo(left, top, left + radius, top);
                strokePath.lineTo(right - radius, top);
                strokePath.quadTo(right, top, right, top + radius);
                strokePath.lineTo(right, rightStrokeBottom);

                // Preenchimento interno contínuo
                QPainterPath fillPath = strokePath;
                fillPath.lineTo(right, fillBottom);
                fillPath.lineTo(left, fillBottom);
                fillPath.closeSubpath();
                painter->fillPath(fillPath, winColor);

                // Traço fino com cantos e pontas limpos
                QPen pen(borderColor, 1.0);
                pen.setCapStyle(Qt::FlatCap);
                pen.setJoinStyle(Qt::RoundJoin);
                painter->setPen(pen);
                painter->strokePath(strokePath, pen);

                painter->restore();
                return;
            }
        }
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    /**
     * @brief Renders the body frame of the QTabWidget with clean matching openings.
     * @param element The primitive element to render.
     * @param option Style options containing frame and selected tab geometry.
     * @param painter The QPainter instance.
     * @param widget The widget being painted.
     */
    void drawPrimitive(const PrimitiveElement element, const QStyleOption *option,
                       QPainter *painter, const QWidget *widget) const override {
        if (element == PE_FrameTabWidget) {
            if (const auto *tabFrame = qstyleoption_cast<const QStyleOptionTabWidgetFrame *>(option)) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);

                const QPalette &pal = widget ? widget->palette() : option->palette;
                const QColor winColor = pal.color(QPalette::Window);
                const QColor borderColor = resolveBorderColor(pal);

                const qreal left = tabFrame->rect.left() + 0.5;
                const qreal right = tabFrame->rect.right() - 0.5;
                const qreal top = tabFrame->rect.top() + 0.5;
                const qreal bottom = tabFrame->rect.bottom() - 0.5;

                // Preenche o corpo com a cor Window (do splitter)
                painter->fillRect(tabFrame->rect.adjusted(1, 1, -1, -1), winColor);

                QPen pen(borderColor, 1.0);
                pen.setCapStyle(Qt::FlatCap);
                pen.setJoinStyle(Qt::RoundJoin);
                painter->setPen(pen);

                const QRect selTab = tabFrame->selectedTabRect;
                if (selTab.isValid() && !selTab.isEmpty()) {
                    bool isLastSelTab = false;
                    if (const auto *tabWidget = qobject_cast<const QTabWidget *>(widget)) {
                        if (tabWidget->count() > 0 && tabWidget->currentIndex() == tabWidget->count() - 1) {
                            isLastSelTab = true;
                        }
                    }

                    const qreal selLeft = selTab.left() + 0.5;
                    // Alinhado com a extensão da aba ativa (recuando 2px na última aba)
                    const qreal selRight = isLastSelTab ? static_cast<qreal>(selTab.right()) : (selTab.right() + 2.0);

                    if (selLeft > left + 1.0)
                        painter->drawLine(QPointF(left, top), QPointF(selLeft - 0.5, top));
                    if (selRight < right - 1.0)
                        painter->drawLine(QPointF(selRight, top), QPointF(right, top));
                } else {
                    painter->drawLine(QPointF(left, top), QPointF(right, top));
                }

                // Linha lateral esquerda padrão
                painter->drawLine(QPointF(left, top), QPointF(left, bottom));

                // Linhas inferior e lateral direita padrão
                painter->drawLine(QPointF(left, bottom), QPointF(right, bottom));
                painter->drawLine(QPointF(right, top), QPointF(right, bottom));

                painter->restore();
                return;
            }
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

#endif // THEME_HPP