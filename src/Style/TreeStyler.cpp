/**
 * @file TreeStyler.cpp
 * @brief Implementation of TreeStyler.
 */

#include <QApplication>
#include <QChildEvent>
#include <QHeaderView>
#include <QMetaObject>

#include <TreeBranchStyle.hpp>

#include "TreeStyler.hpp"

/**
 * @brief Applies or updates the rounded border, corner overlay, item padding, header style, and branch style on a QTreeView.
 * @param tree Target QTreeView instance.
 * @param radius Corner radius in pixels.
 * @param padding Inner horizontal item margin in pixels.
 * @param borderColor Optional explicit border color; invalid resolves automatically from palette.
 * @return Pointer to the active TreeStyler instance, or nullptr if @p tree is null.
 */
TreeStyler *TreeStyler::apply(QTreeView *tree, const qreal radius, const int padding, const QColor &borderColor) {
    if (!tree)
        return nullptr;

    if (auto *existing = tree->findChild<TreeStyler *>(QStringLiteral("__roundedTreeStyler"),
                                                       Qt::FindDirectChildrenOnly)) {
        existing->radius = radius;
        existing->padding = qMax(0, padding);
        existing->borderColor = borderColor;
        existing->applySelectionPalette();
        if (existing->delegate) {
            existing->delegate->setPadding(existing->padding);
            tree->doItemsLayout();
        }
        if (existing->overlay) {
            existing->overlay->setRadius(radius);
            existing->overlay->setBorderColor(borderColor);
        }
        existing->updateOverlay();
        return existing;
    }

    return new TreeStyler(tree, radius, padding, borderColor);
}

/**
 * @brief Constructs the styler, configures Base background, padding delegate, branch/header style, and attaches the overlay.
 * @param tree Target QTreeView instance.
 * @param radius Corner radius in pixels.
 * @param padding Inner horizontal item margin in pixels.
 * @param borderColor Optional explicit border color.
 */
TreeStyler::TreeStyler(QTreeView *tree, const qreal radius, const int padding, const QColor &borderColor)
    : QObject(tree), borderColor(borderColor), tree(tree), radius(radius), padding(qMax(0, padding)) {
    setObjectName(QStringLiteral("__roundedTreeStyler"));

    tree->setAttribute(Qt::WA_StaticContents, false);
    tree->setAttribute(Qt::WA_OpaquePaintEvent, false);
    tree->setAttribute(Qt::WA_NoSystemBackground, false);
    tree->setBackgroundRole(QPalette::Base);
    tree->setAutoFillBackground(true);
    if (tree->viewport()) {
        tree->viewport()->setBackgroundRole(QPalette::Base);
        tree->viewport()->setAutoFillBackground(true);
    }

    applySelectionPalette();

    auto *treeStyle = new TreeBranchStyle(tree->style(), this);
    tree->setStyle(treeStyle);
    if (tree->header())
        tree->header()->setStyle(treeStyle);

    if (!tree->itemDelegate() || tree->itemDelegate()->metaObject() == &QStyledItemDelegate::staticMetaObject) {
        delegate = new TreeItemDelegate(tree, this->padding, this);
        tree->setItemDelegate(delegate);
    }

    tree->setFrameShape(QFrame::NoFrame);
    tree->setLineWidth(0);
    tree->setMidLineWidth(0);
    tree->setContentsMargins(1, 1, 1, 1);
    tree->setProperty("__hasRoundedBorderOverlay", true);

    tree->installEventFilter(this);
    for (QObject *child: tree->children()) {
        if (child && child->isWidgetType())
            child->installEventFilter(this);
    }

    updateOverlay();
}

/**
 * @brief Applies 50% transparency to QPalette::Highlight and aligns QPalette::HighlightedText with QPalette::Text.
 */
void TreeStyler::applySelectionPalette() {
    if (!tree || updatingPalette)
        return;

    const QPalette appPal = QApplication::palette(tree);
    QPalette pal = tree->palette();
    bool changed = false;

    for (const QPalette::ColorGroup group: {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        QColor highlight = appPal.color(group, QPalette::Highlight);
        highlight.setAlpha(group == QPalette::Active ? 100 : qMin(highlight.alpha(), 100));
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
        tree->setPalette(pal);
        updatingPalette = false;
    }
}

/**
 * @brief Synchronizes overlay geometry, visibility, and Z-order across tree and child widget events.
 * @param watched Object that received the event.
 * @param event Event instance being processed.
 * @return Result of QObject::eventFilter.
 */
bool TreeStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == tree) {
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
                if (const auto *childEvent = dynamic_cast<QChildEvent *>(event)) {
                    if (QObject *child = childEvent->child(); child && child != overlay) {
                        if (child->isWidgetType())
                            child->installEventFilter(this);
                        if (overlay) {
                            overlay->raise();
                            overlay->update();
                        }
                    }
                }
                break;
            default:
                break;
        }
    } else if (watched && watched != overlay && watched->parent() == tree && tree->isVisible()) {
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
 * @brief Creates the overlay if needed and ensures it matches the tree rect at the top of the Z-order.
 */
void TreeStyler::updateOverlay() {
    if (!tree || creatingOverlay)
        return;

    if (!overlay) {
        creatingOverlay = true;
        overlay = new TreeOverlay(tree, radius, borderColor);
        creatingOverlay = false;
    }

    if (overlay->geometry() != tree->rect())
        overlay->setGeometry(tree->rect());
    if (!overlay->isVisible())
        overlay->show();
    overlay->raise();
}
