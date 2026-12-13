/**
 * @file Theme.cpp
 * @brief Implementation of the Theme class to manage application styling.
 */

#include <QApplication>

#include <Fonts.hpp>
#include <TabActiveStyle.hpp>
#include <Theme.hpp>

/**
 * @brief Applies the custom theme settings to the application.
 */
void Theme::applyTheme() {
    QPalette palette = QApplication::palette();
    QColor originalActiveColor = palette.color(QPalette::Active, QPalette::Highlight);
    QColor originalInactiveColor = palette.color(QPalette::Inactive, QPalette::Highlight);

    originalActiveColor.setAlpha(60);
    originalInactiveColor.setAlpha(60);

    palette.setColor(QPalette::Active, QPalette::Highlight, originalActiveColor);
    palette.setColor(QPalette::Inactive, QPalette::Highlight, originalInactiveColor);

    QApplication::setPalette(palette);
    QApplication::setFont(Fonts::getSystemFont());
    QApplication::setStyle(new TabActiveStyle(QApplication::style()));
}
