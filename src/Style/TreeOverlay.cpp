/**
 * @file TreeOverlay.cpp
 * @brief Implementation of TreeOverlay.
 */

#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include "TreeOverlay.hpp"

/**
 * @brief Constructs the overlay widget over a QTreeView.
 * @param parent Target QTreeView parent widget.
 * @param radius Corner radius in pixels.
 * @param borderColor Optional explicit border color; invalid resolves automatically from palette.
 */
TreeOverlay::TreeOverlay(QWidget *parent, const qreal radius, const QColor &borderColor)
    : QWidget(parent), radius(radius), borderColor(borderColor) {
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setFocusPolicy(Qt::NoFocus);
}

/**
 * @brief Updates the corner radius and triggers a repaint.
 * @param r New corner radius in pixels.
 */
void TreeOverlay::setRadius(const qreal r) {
    radius = r;
    update();
}

/**
 * @brief Updates the border color and triggers a repaint.
 * @param bColor New border color; invalid resolves automatically from palette.
 */
void TreeOverlay::setBorderColor(const QColor &bColor) {
    borderColor = bColor;
    update();
}

/**
 * @brief Paints the outer window-colored corner masks and the 1px rounded border.
 * @param event Paint event.
 */
void TreeOverlay::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QWidget *ref = parentWidget() && parentWidget()->parentWidget()
                             ? parentWidget()->parentWidget()
                             : parentWidget();
    const QPalette &pal = ref ? ref->palette() : palette();
    const QColor bg = pal.color(QPalette::Window);

    QColor strokeColor = borderColor;
    if (!strokeColor.isValid()) {
        strokeColor = (bg.lightness() < 128)
                          ? QColor(255, 255, 255, 70)
                          : QColor(0, 0, 0, 70);
    }

    const QRectF fullRect(rect());
    const QRectF borderRect = fullRect.adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal rad = qMin(radius, qMin(borderRect.width(), borderRect.height()) * 0.5);

    QPainterPath outer;
    outer.addRect(fullRect);

    QPainterPath inner;
    inner.addRoundedRect(borderRect, rad, rad);

    painter.fillPath(outer.subtracted(inner), bg);

    QPen pen(strokeColor, 1.0);
    pen.setCapStyle(Qt::FlatCap);
    pen.setJoinStyle(Qt::MiterJoin);
    painter.strokePath(inner, pen);
}