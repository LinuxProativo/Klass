/**
 * @file Theme.hpp
 * @brief Header for custom theme.
 */

#ifndef THEME_HPP
#define THEME_HPP

#include <QObject>
#include <QProxyStyle>
#include <QApplication>

/**
 * @class Theme
 * @brief Class responsible for managing and applying application-wide styles.
 */
class Theme : public QObject {
    Q_OBJECT

public:
    static void applyTheme();
};

#endif
