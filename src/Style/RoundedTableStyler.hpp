/**
* @file RoundedTableStyler.hpp
 * @brief Dedicated styler to apply a 1px border and 5px rounded corners on all 4 corners of a QTableView.
 */

#ifndef ROUNDED_TABLE_STYLER_HPP
#define ROUNDED_TABLE_STYLER_HPP

#include <QObject>
#include <QPointer>
#include <QTableView>

/**
 * @class RoundedTableStyler
 * @brief Applies a 5px rounded frame and corner clipping to an individual QTableView.
 */
class RoundedTableStyler final : public QObject {
    Q_OBJECT

public:
    static RoundedTableStyler *apply(QTableView *table);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit RoundedTableStyler(QTableView *table);
    void updateOverlay();

    QPointer<QTableView> m_table;
    QPointer<QWidget> m_overlay;
    bool m_creatingOverlay = false;
};

#endif