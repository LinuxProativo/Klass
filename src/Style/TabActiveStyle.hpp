/**
 * @file TabActiveStyle.hpp
 * @brief Proxy style for integrated QTabWidget outlines, QSplitter dividers, and pill QScrollBars.
 */

#ifndef TAB_ACTIVE_STYLE_HPP
#define TAB_ACTIVE_STYLE_HPP

#include <QProxyStyle>

/**
 * @class TabActiveStyle
 * @brief Custom proxy style to render an integrated outline and unified background for QTabWidget, QSplitter, and QScrollBar.
 */
class TabActiveStyle final : public QProxyStyle {
    Q_OBJECT

public:
    explicit TabActiveStyle(QStyle *baseStyle = nullptr);

    void polish(QWidget *widget) override;

    [[nodiscard]] int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr,
                                  const QWidget *widget = nullptr) const override;

    [[nodiscard]] QRect subElementRect(SubElement element, const QStyleOption *option,
                                       const QWidget *widget) const override;

    [[nodiscard]] QRect subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl,
                                       const QWidget *widget) const override;

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override;

    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter,
                            const QWidget *widget) const override;

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override;

private:
    [[nodiscard]] static QColor resolveBorderColor(const QPalette &palette);

    [[nodiscard]] static QColor resolveInactiveBorderColor(const QPalette &palette);

    [[nodiscard]] static QColor resolveInactiveBackground(const QPalette &palette);

    [[nodiscard]] static QColor resolveScrollBarBackground(const QPalette &fallbackPal, const QWidget *widget);

    [[nodiscard]] static bool hasRoundedOverlayContainer(const QWidget *widget);
};

#endif
