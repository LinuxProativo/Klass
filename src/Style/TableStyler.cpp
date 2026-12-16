/**
 * @file TableStyler.cpp
 * @brief Implementation of TableStyler.
 */

#include <QApplication>
#include <QEvent>
#include <QHeaderView>
#include <QMetaObject>

#include <TableStyle.hpp>

#include "TableStyler.hpp"

/**
 * @brief Applies or updates the rounded border, corner overlay, Base background, and header style on a QTableView.
 * @param table Target QTableView instance.
 * @param radius Corner radius in pixels.
 * @param borderColor Optional explicit border color; invalid resolves automatically from palette.
 * @return Pointer to the active TableStyler instance, or nullptr if @p table is null.
 */
TableStyler *TableStyler::apply(QTableView *table, const qreal radius, const QColor &borderColor) {
    if (!table)
        return nullptr;

    if (auto *existing = table->findChild<TableStyler *>(QStringLiteral("__roundedTableStyler"),
                                                         Qt::FindDirectChildrenOnly)) {
        existing->radius = radius;
        existing->borderColor = borderColor;
        existing->applySelectionPalette();
        if (existing->overlay) {
            existing->overlay->setRadius(radius);
            existing->overlay->setBorderColor(borderColor);
        }
        existing->updateOverlay();
        return existing;
    }

    return new TableStyler(table, radius, borderColor);
}

/**
 * @brief Enables or disables horizontal row grid lines for a styled QTableView.
 * @param table Target QTableView instance.
 * @param show True to render horizontal row dividers, false to hide them.
 */
void TableStyler::setHorizontalGrid(QTableView *table, const bool show) {
    if (!table)
        return;

    if (table->property("__tableHorizontalGrid").toBool() == show)
        return;

    table->setProperty("__tableHorizontalGrid", show);
    if (table->viewport())
        table->viewport()->update();
}

/**
 * @brief Constructs the styler, configures Base background and TableStyle, and attaches the overlay.
 * @param table Target QTableView instance.
 * @param radius Corner radius in pixels.
 * @param borderColor Optional explicit border color.
 */
TableStyler::TableStyler(QTableView *table, const qreal radius, const QColor &borderColor)
    : QObject(table), borderColor(borderColor), table(table), radius(radius) {
    setObjectName(QStringLiteral("__roundedTableStyler"));

    table->setAttribute(Qt::WA_StaticContents, false);
    table->setAttribute(Qt::WA_OpaquePaintEvent, false);
    table->setAttribute(Qt::WA_NoSystemBackground, false);
    table->setBackgroundRole(QPalette::Base);
    table->setAutoFillBackground(true);

    if (table->viewport()) {
        table->viewport()->setAttribute(Qt::WA_Hover, false);
        table->viewport()->setBackgroundRole(QPalette::Base);
        table->viewport()->setAutoFillBackground(true);
    }

    applySelectionPalette();

    auto *tableStyle = new TableStyle(table->style(), this);
    table->setStyle(tableStyle);
    if (table->horizontalHeader())
        table->horizontalHeader()->setStyle(tableStyle);
    if (table->verticalHeader())
        table->verticalHeader()->setStyle(tableStyle);

    table->setFrameShape(QFrame::NoFrame);
    table->setLineWidth(0);
    table->setMidLineWidth(0);
    table->setContentsMargins(1, 1, 1, 1);
    table->setShowGrid(false);
    table->setCornerButtonEnabled(false);
    table->setProperty("__hasRoundedBorderOverlay", true);

    table->installEventFilter(this);
    for (QObject *child: table->children()) {
        if (child && child->isWidgetType())
            child->installEventFilter(this);
    }

    updateOverlay();
}

/**
 * @brief Applies 50% transparency to QPalette::Highlight and aligns QPalette::HighlightedText with QPalette::Text.
 */
void TableStyler::applySelectionPalette() {
    if (!table || updatingPalette)
        return;

    const QPalette appPal = QApplication::palette(table);
    QPalette pal = table->palette();
    bool changed = false;

    for (const QPalette::ColorGroup group: {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        QColor highlight = appPal.color(group, QPalette::Highlight);
        highlight.setAlpha(group == QPalette::Active ? 60 : qMin(highlight.alpha(), 60));
        if (pal.color(group, QPalette::Highlight) != highlight) {
            pal.setColor(group, QPalette::Highlight, highlight);
            changed = true;
        }

        if (const QColor text = pal.color(group, QPalette::Text);
            pal.color(group, QPalette::HighlightedText) != text) {
            pal.setColor(group, QPalette::HighlightedText, text);
            changed = true;
        }
    }

    if (changed) {
        updatingPalette = true;
        table->setPalette(pal);
        updatingPalette = false;
    }
}

/**
 * @brief Synchronizes overlay geometry, visibility, and Z-order across table and child widget events.
 * @param watched Object that received the event.
 * @param event Event instance being processed.
 * @return Result of QObject::eventFilter.
 */
bool TableStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == table) {
        switch (event->type()) {
            case QEvent::PaletteChange:
            case QEvent::ApplicationPaletteChange:
                applySelectionPalette();
                updateOverlay();
                if (overlay)
                    overlay->update();
                break;
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::LayoutRequest:
            case QEvent::ParentChange:
            case QEvent::ZOrderChange:
                updateOverlay();
                if (overlay)
                    overlay->update();
                break;
            case QEvent::ChildAdded:
                if (QObject *child = dynamic_cast<QChildEvent *>(event)->child();
                    child && child != overlay) {
                    if (child->isWidgetType())
                        child->installEventFilter(this);
                    if (overlay) {
                        overlay->raise();
                        overlay->update();
                    }
                }
                break;
            default:
                break;
        }
    } else if (watched && watched != overlay && watched->parent() == table && table->isVisible()) {
        switch (event->type()) {
            case QEvent::Show:
            case QEvent::Hide:
            case QEvent::Resize:
            case QEvent::ZOrderChange:
                if (overlay) {
                    overlay->raise();
                    overlay->update();
                    QMetaObject::invokeMethod(this, [this] {
                        updateOverlay();
                        if (overlay)
                            overlay->update();
                    }, Qt::QueuedConnection);
                }
                break;
            default:
                break;
        }
    }

    return QObject::eventFilter(watched, event);
}

/**
 * @brief Creates the overlay if needed and ensures it matches the table rect at the top of the Z-order.
 */
void TableStyler::updateOverlay() {
    if (!table || creatingOverlay)
        return;

    if (!overlay) {
        creatingOverlay = true;
        overlay = new TableOverlay(table, radius, borderColor);
        creatingOverlay = false;
    }

    if (overlay->geometry() != table->rect())
        overlay->setGeometry(table->rect());
    if (!overlay->isVisible())
        overlay->show();
    overlay->raise();
}
