/**
 * @file TableStyler.hpp
 * @brief Dedicated styler to apply a 1px border, 5px rounded corners, unified headers, and horizontal grid to a QTableView.
 */

#ifndef TABLE_STYLER_HPP
#define TABLE_STYLER_HPP

#include <QColor>
#include <QPointer>
#include <QTableView>

#include <TableOverlay.hpp>

/**
 * @class TableStyler
 * @brief Applies a 5px rounded frame, corner clipping, and unified header/grid styling to an individual QTableView.
 */
class TableStyler final : public QObject {
    Q_OBJECT

public:
    static TableStyler *apply(QTableView *table, qreal radius = 5.0, const QColor &borderColor = QColor());

    static void setHorizontalGrid(QTableView *table, bool show);

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit TableStyler(QTableView *table, qreal radius, const QColor &borderColor);

    void applySelectionPalette();

    void updateOverlay();

    QColor borderColor{};
    QPointer<QTableView> table{};
    QPointer<TableOverlay> overlay{};
    qreal radius = 5.0;
    bool creatingOverlay = false, updatingPalette = false;
};

#endif
