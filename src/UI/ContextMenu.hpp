/**
 * @file ContextMenu.hpp
 * @brief Custom QMenu implementation applying IconContextMenu for enlarged 24px icons.
 */

#ifndef CONTEXTMENU_HPP
#define CONTEXTMENU_HPP

#include <QMenu>

/**
 * @class ContextMenu
 * @brief Custom QMenu that automatically applies IconContextMenu upon creation.
 */
class ContextMenu final : public QMenu {
    Q_OBJECT

public:
    explicit ContextMenu(QWidget *parent = nullptr);

    explicit ContextMenu(const QString &title, QWidget *parent = nullptr);

    ContextMenu *addContextMenu(const QString &title);
};

#endif
