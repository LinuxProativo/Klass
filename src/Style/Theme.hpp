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
#include <QStyleOptionTab>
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
     * @brief Controla métricas críticas para neutralizar interferências de temas externos.
     */
    int pixelMetric(const PixelMetric metric, const QStyleOption *option = nullptr,
                    const QWidget *widget = nullptr) const override {
        switch (metric) {
            case PM_TabBarTabOverlap:
                return 0; // Impede que temas de sistema criem vão vazio entre abas
            case PM_TabBarTabShiftHorizontal:
                return 0; // ZERA o deslocamento de 1px para a direita que temas injetam na aba selecionada
            case PM_TabBarTabShiftVertical:
                return 0; // ZERA o salto vertical ao selecionar a aba
            case PM_TabBarBaseOverlap:
                return 1; // Mantém a barra perfeitamente nivelada à moldura
            default:
                return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }

    /**
     * @brief Cor de borda principal (aba ativa e contorno da janela).
     */
    static QColor resolveBorderColor(const QPalette &palette) {
        const QColor win = palette.color(QPalette::Window);
        return (win.lightness() < 128)
            ? QColor(255, 255, 255, 80) // Tema escuro (branco luminoso suave)
            : QColor(0, 0, 0, 80);     // Tema claro (branco puro)
    }

    /**
     * @brief Cor de borda discreta para abas inativas.
     */
    static QColor resolveInactiveBorderColor(const QPalette &palette, bool hover) {
        const QColor win = palette.color(QPalette::Window);
        const bool isDark = win.lightness() < 128;
        if (isDark) {
            return hover ? QColor(255, 255, 255, 50) : QColor(255, 255, 255, 22);
        }
        return hover ? QColor(0, 0, 0, 60)       : QColor(0, 0, 0, 40);
    }

    /**
     * @brief Fundo adaptativo para as abas inativas e estado de hover.
     */
    static QColor resolveInactiveBackground(const QPalette &palette, bool hover) {
        const QColor win = palette.color(QPalette::Window);
        const bool isDark = win.lightness() < 128;
        if (isDark) {
            return hover ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 45);
        }
        return hover ? QColor(0, 0, 0, 16)       : QColor(0, 0, 0, 8);
    }

    /**
     * @brief Renderiza tanto abas ativas quanto inativas com precisão geométrica.
     */
    void drawControl(const ControlElement element, const QStyleOption *option,
                     QPainter *painter, const QWidget *widget) const override {
        // Estilização do rótulo de texto (deixa abas inativas visualmente mais discretas)
        if (element == CE_TabBarTabLabel) {
            if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
                QStyleOptionTab opt = *tab;
                if (!(opt.state & State_Selected)) {
                    QColor txtColor = opt.palette.color(QPalette::WindowText);
                    txtColor.setAlpha(opt.state & State_MouseOver ? 220 : 150);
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

                constexpr qreal radius = 4.0;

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

                // ==================== ABA ATIVA ====================
                if (tab->state & State_Selected) {
                    const qreal left = tab->rect.left() + 0.5;
                    // Avança +2px nas intermediárias para fechar o vão; recua na última
                    const qreal right = isLastTab ? static_cast<qreal>(tab->rect.right()) : (tab->rect.right() + 2.5);
                    const qreal top = tab->rect.top() + 0.5;

                    const qreal leftStrokeBottom = isFirstTab ? (tab->rect.bottom() + 0.5) : tab->rect.bottom();
                    const qreal rightStrokeBottom = tab->rect.bottom();
                    const qreal fillBottom = tab->rect.bottom() + 1.0;

                    QPainterPath strokePath;
                    strokePath.moveTo(left, leftStrokeBottom);
                    strokePath.lineTo(left, top + radius);
                    strokePath.quadTo(left, top, left + radius, top);
                    strokePath.lineTo(right - radius, top);
                    strokePath.quadTo(right, top, right, top + radius);
                    strokePath.lineTo(right, rightStrokeBottom);

                    // Preenchimento contínuo unindo ao corpo do frame
                    QPainterPath fillPath = strokePath;
                    fillPath.lineTo(right, fillBottom);
                    fillPath.lineTo(left, fillBottom);
                    fillPath.closeSubpath();
                    painter->fillPath(fillPath, winColor);

                    // Traço da aba ativa
                    QPen pen(borderColor, 1.0);
                    pen.setCapStyle(Qt::FlatCap);
                    pen.setJoinStyle(Qt::RoundJoin);
                    painter->setPen(pen);
                    painter->strokePath(strokePath, pen);

                    painter->restore();
                    return;
                }

                // =================== ABA INATIVA ===================
                const bool isHover = (tab->state & State_MouseOver);
                const QColor inBg = resolveInactiveBackground(pal, isHover);
                const QColor inBorder = resolveInactiveBorderColor(pal, isHover);

                const qreal inLeft = tab->rect.left() + 0.5;
                const qreal inRight = isLastTab ? tab->rect.right() - 0.5 : (tab->rect.right() + 0.5);
                const qreal inTop = tab->rect.top() + 1.0;
                const qreal inBottom = tab->rect.bottom() - 0.5;

                // Contorno e preenchimento da aba inativa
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
                    const qreal selRight = isLastSelTab ? static_cast<qreal>(selTab.right()) : (selTab.right() + 2.5);

                    if (selLeft > left + 1.0)
                        painter->drawLine(QPointF(left, top), QPointF(selLeft + 0.5, top));
                    if (selRight < right - 1.0)
                        painter->drawLine(QPointF(selRight - 1.0, top), QPointF(right, top));
                } else {
                    painter->drawLine(QPointF(left, top), QPointF(right, top));
                }

                painter->drawLine(QPointF(left, top), QPointF(left, bottom));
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
