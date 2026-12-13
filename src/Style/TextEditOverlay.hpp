/**
 * @file TextEditOverlay.hpp
 * @brief Overlay widget that masks outer corners and draws a 1px rounded border over QTextEdit.
 */

#ifndef TEXTEDIT_OVERLAY_HPP
#define TEXTEDIT_OVERLAY_HPP

#include <QColor>
#include <QWidget>

/**
 * @class TextEditOverlay
 * @brief Mouse-transparent overlay widget that masks outer corners and draws a 1px rounded border.
 */
class TextEditOverlay final : public QWidget {
    Q_OBJECT

public:
    explicit TextEditOverlay(QWidget *parent, qreal radius, const QColor &borderColor);

    void setRadius(qreal radius);

    void setBorderColor(const QColor &borderColor);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal m_radius = 5.0;
    QColor m_borderColor{};
};

#endif