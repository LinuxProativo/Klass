/**
 * @file Theme.hpp
 * @brief Header for custom application theme management.
 */

#ifndef THEME_HPP
#define THEME_HPP

#include <QObject>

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
