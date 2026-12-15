/**
 * @file TableOverlay.hpp
 * @brief Overlay widget that masks outer corners and draws a 1px rounded border over QTableView.
 */

#ifndef TABLE_OVERLAY_HPP
#define TABLE_OVERLAY_HPP

#include <QColor>
#include <QWidget>

/**
 * @class TableOverlay
 * @brief Mouse-transparent overlay widget that masks outer corners and draws a 1px rounded border.
 */
class TableOverlay final : public QWidget {
    Q_OBJECT

public:
    explicit TableOverlay(QWidget *parent, qreal radius, const QColor &borderColor);

    void setRadius(qreal r);

    void setBorderColor(const QColor &bColor);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal radius = 5.0;
    QColor borderColor{};
};

#endif
