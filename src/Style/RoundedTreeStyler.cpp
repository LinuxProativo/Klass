/**
 * @file RoundedTreeStyler.cpp
 * @brief Implementation of RoundedTreeStyler.
 */

#include "RoundedTreeStyler.hpp"

#include <RoundedTreeOverlay.hpp>
#include <TreeBranchStyle.hpp>

#include <QChildEvent>
#include <QEvent>
#include <QMetaObject>

/**
 * @brief Applies or updates the rounded border, corner overlay, and branch style on a QTreeView.
 * @param tree Target QTreeView instance.
 * @param radius Corner radius in pixels.
 * @param borderColor Optional explicit border color; invalid resolves automatically from palette.
 * @return Pointer to the active RoundedTreeStyler instance, or nullptr if @p tree is null.
 */
RoundedTreeStyler *RoundedTreeStyler::apply(QTreeView *tree, const qreal radius, const QColor &borderColor) {
    if (!tree) {
        return nullptr;
    }

    if (auto *existing = tree->findChild<RoundedTreeStyler *>(QStringLiteral("__roundedTreeStyler"),
                                                             Qt::FindDirectChildrenOnly)) {
        existing->m_radius = radius;
        existing->m_borderColor = borderColor;
        if (existing->m_overlay) {
            existing->m_overlay->setRadius(radius);
            existing->m_overlay->setBorderColor(borderColor);
        }
        existing->updateOverlay();
        return existing;
    }

    return new RoundedTreeStyler(tree, radius, borderColor);
}

/**
 * @brief Constructs the styler, configures Base background and branch style, and attaches the overlay.
 * @param tree Target QTreeView instance.
 * @param radius Corner radius in pixels.
 * @param borderColor Optional explicit border color.
 */
RoundedTreeStyler::RoundedTreeStyler(QTreeView *tree, const qreal radius, const QColor &borderColor)
    : QObject(tree), m_tree(tree), m_radius(radius), m_borderColor(borderColor) {
    setObjectName(QStringLiteral("__roundedTreeStyler"));

    m_tree->setAttribute(Qt::WA_StaticContents, false);
    m_tree->setAttribute(Qt::WA_OpaquePaintEvent, false);
    m_tree->setAttribute(Qt::WA_NoSystemBackground, false);
    m_tree->setBackgroundRole(QPalette::Base);
    m_tree->setAutoFillBackground(true);
    if (m_tree->viewport()) {
        m_tree->viewport()->setBackgroundRole(QPalette::Base);
        m_tree->viewport()->setAutoFillBackground(true);
    }

    m_tree->setStyle(new TreeBranchStyle(m_tree->style(), this));
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setLineWidth(0);
    m_tree->setMidLineWidth(0);
    m_tree->setContentsMargins(1, 1, 1, 1);
    m_tree->setProperty("__hasRoundedBorderOverlay", true);

    m_tree->installEventFilter(this);
    for (QObject *child : m_tree->children()) {
        if (child && child->isWidgetType()) {
            child->installEventFilter(this);
        }
    }

    updateOverlay();
}

/**
 * @brief Synchronizes overlay geometry, visibility, and Z-order across tree and child widget events.
 * @param watched Object that received the event.
 * @param event Event instance being processed.
 * @return Result of QObject::eventFilter.
 */
bool RoundedTreeStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_tree) {
        switch (event->type()) {
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::LayoutRequest:
            case QEvent::ParentChange:
            case QEvent::PaletteChange:
            case QEvent::ZOrderChange:
                updateOverlay();
                if (m_overlay) {
                    m_overlay->update();
                }
                break;
            case QEvent::ChildAdded:
                if (QObject *child = static_cast<QChildEvent *>(event)->child();
                    child && child != m_overlay) {
                    if (child->isWidgetType()) {
                        child->installEventFilter(this);
                    }
                    if (m_overlay) {
                        m_overlay->raise();
                        m_overlay->update();
                    }
                }
                break;
            default:
                break;
        }
    } else if (watched && watched != m_overlay && watched->parent() == m_tree) {
        switch (event->type()) {
            case QEvent::Show:
            case QEvent::Hide:
            case QEvent::Resize:
            case QEvent::ZOrderChange:
                if (m_overlay) {
                    m_overlay->raise();
                    m_overlay->update();
                    QMetaObject::invokeMethod(this, [this] {
                        updateOverlay();
                        if (m_overlay) {
                            m_overlay->update();
                        }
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
void RoundedTreeStyler::updateOverlay() {
    if (!m_tree || m_creatingOverlay) {
        return;
    }

    if (!m_overlay) {
        m_creatingOverlay = true;
        m_overlay = new RoundedTreeOverlay(m_tree, m_radius, m_borderColor);
        m_creatingOverlay = false;
    }

    if (m_overlay->geometry() != m_tree->rect()) {
        m_overlay->setGeometry(m_tree->rect());
    }
    if (!m_overlay->isVisible()) {
        m_overlay->show();
    }
    m_overlay->raise();
}
