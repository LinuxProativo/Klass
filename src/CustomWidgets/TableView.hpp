/**
 * @file TableView.hpp
 * @brief Header for custom TableView.
 */

#ifndef TABLEVIEW_HPP
#define TABLEVIEW_HPP

#include <TableStyler.hpp>

/**
 * @class TableView
 * @brief Custom QTableView wrapper providing standardized behavior, keyboard navigation, clipboard copy, and styling.
 */
class TableView : public QTableView {
    Q_OBJECT

public:
    explicit TableView(QWidget *parent = nullptr);

    void setShowHorizontalGrid(bool show)  { TableStyler::setHorizontalGrid(this, show); }

    void copySelectedRowsText() const;

    void block();

    void ublock();

protected:
    void keyPressEvent(QKeyEvent *event) override;
};

#endif
