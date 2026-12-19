/**
 * @file TextEditStyler.cpp
 * @brief Implementation of TextEditStyler.
 */

#include <QApplication>
#include <QEvent>
#include <QMetaObject>

#include "TextEditStyler.hpp"

namespace {
    /**
     * @brief Helper struct exposing protected QAbstractScrollArea::setViewportMargins legally in C++.
     */
    struct ScrollAreaMarginAccessor : QAbstractScrollArea {
        /**
         * @brief Applies viewport margins to the target scroll area.
         * @param area Target QAbstractScrollArea instance.
         * @param l Left margin in pixels.
         * @param t Top margin in pixels.
         * @param r Right margin in pixels.
         * @param b Bottom margin in pixels.
         */
        static void setMargins(QAbstractScrollArea *area, const int l, const int t, const int r, const int b) {
            constexpr auto fn = static_cast<void (QAbstractScrollArea::*)(int, int, int, int)>(
                &ScrollAreaMarginAccessor::setViewportMargins);
            (area->*fn)(l, t, r, b);
        }
    };
}

/**
 * @brief Applies or updates the rounded border, corner overlay, and internal padding on a QTextEdit.
 * @param edit Target QTextEdit instance.
 * @param radius Corner radius in pixels.
 * @param padding Internal viewport padding in pixels.
 * @param borderColor Optional explicit border color; invalid resolves automatically from palette.
 * @return Pointer to the active TextEditStyler instance, or nullptr if @p edit is null.
 */
TextEditStyler *TextEditStyler::apply(QTextEdit *edit, const qreal radius, const int padding,
                                      const QColor &borderColor) {
    if (!edit)
        return nullptr;

    if (auto *existing = edit->findChild<TextEditStyler *>(QStringLiteral("__roundedTextEditStyler"),
                                                           Qt::FindDirectChildrenOnly)) {
        existing->m_radius = radius;
        existing->m_padding = qMax(0, padding);
        existing->m_borderColor = borderColor;
        existing->applySelectionPalette();
        ScrollAreaMarginAccessor::setMargins(edit, existing->m_padding, existing->m_padding,
                                             existing->m_padding, existing->m_padding);
        if (existing->m_overlay) {
            existing->m_overlay->setRadius(radius);
            existing->m_overlay->setBorderColor(borderColor);
        }
        existing->updateOverlay();
        return existing;
    }

    return new TextEditStyler(edit, radius, padding, borderColor);
}

/**
 * @brief Constructs the styler, configures Base background, padding, and attaches the overlay.
 * @param edit Target QTextEdit instance.
 * @param radius Corner radius in pixels.
 * @param padding Internal viewport padding in pixels.
 * @param borderColor Optional explicit border color.
 */
TextEditStyler::TextEditStyler(QTextEdit *edit, const qreal radius, const int padding,
                               const QColor &borderColor)
    : QObject(edit), m_edit(edit), m_radius(radius), m_padding(qMax(0, padding)), m_borderColor(borderColor) {
    setObjectName(QStringLiteral("__roundedTextEditStyler"));

    m_edit->setAttribute(Qt::WA_StaticContents, false);
    m_edit->setAttribute(Qt::WA_OpaquePaintEvent, false);
    m_edit->setAttribute(Qt::WA_NoSystemBackground, false);
    m_edit->setBackgroundRole(QPalette::Base);
    m_edit->setAutoFillBackground(true);
    if (m_edit->viewport()) {
        m_edit->viewport()->setBackgroundRole(QPalette::Base);
        m_edit->viewport()->setAutoFillBackground(true);
    }

    applySelectionPalette();

    m_edit->setFrameShape(QFrame::NoFrame);
    m_edit->setLineWidth(0);
    m_edit->setMidLineWidth(0);
    m_edit->setContentsMargins(1, 1, 1, 1);
    m_edit->setProperty("__hasRoundedBorderOverlay", true);
    ScrollAreaMarginAccessor::setMargins(m_edit, m_padding, m_padding, m_padding, m_padding);

    m_edit->installEventFilter(this);
    for (QObject *child: m_edit->children()) {
        if (child && child->isWidgetType())
            child->installEventFilter(this);
    }

    updateOverlay();
}

/**
 * @brief Applies 50% transparency to QPalette::Highlight and aligns QPalette::HighlightedText with QPalette::Text.
 */
void TextEditStyler::applySelectionPalette() {
    if (!m_edit || m_updatingPalette)
        return;

    const QPalette appPal = QApplication::palette(m_edit);
    QPalette pal = m_edit->palette();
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
        m_updatingPalette = true;
        m_edit->setPalette(pal);
        m_updatingPalette = false;
    }
}

/**
 * @brief Synchronizes overlay geometry, visibility, and Z-order across edit and child widget events.
 * @param watched Object that received the event.
 * @param event Event instance being processed.
 * @return Result of QObject::eventFilter.
 */
bool TextEditStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_edit) {
        switch (event->type()) {
            case QEvent::PaletteChange:
            case QEvent::ApplicationPaletteChange:
            case QEvent::StyleChange:
                applySelectionPalette();
                updateOverlay();
                if (m_overlay)
                    m_overlay->update();
                break;
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::LayoutRequest:
            case QEvent::ParentChange:
            case QEvent::ZOrderChange:
                updateOverlay();
                if (m_overlay)
                    m_overlay->update();
                break;
            case QEvent::ChildAdded:
                if (QObject *child = static_cast<QChildEvent *>(event)->child();
                    child && child != m_overlay) {
                    if (child->isWidgetType())
                        child->installEventFilter(this);
                    if (m_overlay) {
                        m_overlay->raise();
                        m_overlay->update();
                    }
                }
                break;
            default:
                break;
        }
    } else if (watched && watched != m_overlay && watched->parent() == m_edit && m_edit->isVisible()) {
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
                        if (m_overlay)
                            m_overlay->update();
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
 * @brief Creates the overlay if needed and ensures it matches the edit rect at the top of the Z-order.
 */
void TextEditStyler::updateOverlay() {
    if (!m_edit || m_creatingOverlay)
        return;

    if (!m_overlay) {
        m_creatingOverlay = true;
        m_overlay = new TextEditOverlay(m_edit, m_radius, m_borderColor);
        m_creatingOverlay = false;
    }

    if (m_overlay->geometry() != m_edit->rect())
        m_overlay->setGeometry(m_edit->rect());
    if (!m_overlay->isVisible())
        m_overlay->show();
    m_overlay->raise();
}
