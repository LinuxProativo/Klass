/**
 * @file IconContextMenu.hpp
 * @brief Custom QProxyStyle enforcing 24px icons in context menus across system themes.
 */

#ifndef ICONCONTEXTMENU_HPP
#define ICONCONTEXTMENU_HPP

#include <QProxyStyle>

/**
 * @class IconContextMenu
 * @brief Proxy style that enforces 24px menu item icons regardless of the active system theme.
 */
class IconContextMenu final : public QProxyStyle {
    Q_OBJECT

public:
    explicit IconContextMenu(QObject *parent = nullptr);

    [[nodiscard]] int pixelMetric(PixelMetric metric, const QStyleOption *option,
                                  const QWidget *widget) const override;

    [[nodiscard]] QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size,
                                         const QWidget *widget) const override;

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override;
};

#endif