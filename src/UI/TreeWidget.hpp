/**
 * @file TreeWidget.hpp
 * @brief Header for customized QTreeView with context menu and clipboard support.
 */

#ifndef TREEWIDGET_HPP
#define TREEWIDGET_HPP

#include <QTreeView>

/**
 * @class TreeWidget
 * @brief Custom QTreeView with context menu and text copying support.
 */
class TreeWidget : public QTreeView {
    Q_OBJECT

public:
    explicit TreeWidget(QWidget *parent = nullptr);

    void copySelectedItemsText() const;

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void showContextMenu(const QPoint &pos);
};

#endif
