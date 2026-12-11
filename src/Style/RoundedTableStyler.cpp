/**
 * @file RoundedTableStyler.cpp
 * @brief Implementation of RoundedTableStyler.
 */

#include "RoundedTableStyler.hpp"

#include <QChildEvent>
#include <QEvent>
#include <QMetaObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QWidget>

namespace {

class RoundedTableOverlay final : public QWidget {
public:
    explicit RoundedTableOverlay(QWidget *parent) : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setFocusPolicy(Qt::NoFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QWidget *ref = parentWidget() && parentWidget()->parentWidget()
                                 ? parentWidget()->parentWidget()
                                 : parentWidget();
        const QPalette &pal = ref ? ref->palette() : palette();
        const QColor bg = pal.color(QPalette::Window);
        const QColor borderColor = (bg.lightness() < 128)
                                       ? QColor(255, 255, 255, 70)
                                       : QColor(0, 0, 0, 70);

        const QRectF fullRect(rect());
        const QRectF borderRect = fullRect.adjusted(0.5, 0.5, -0.5, -0.5);
        const qreal radius = qMin<qreal>(5.0, qMin(borderRect.width(), borderRect.height()) * 0.5);

        QPainterPath outer;
        outer.addRect(fullRect);

        QPainterPath inner;
        inner.addRoundedRect(borderRect, radius, radius);

        painter.fillPath(outer.subtracted(inner), bg);

        QPen pen(borderColor, 1.0);
        pen.setCapStyle(Qt::FlatCap);
        pen.setJoinStyle(Qt::MiterJoin);
        painter.strokePath(inner, pen);
    }
};

} // namespace

RoundedTableStyler *RoundedTableStyler::apply(QTableView *table) {
    if (!table) {
        return nullptr;
    }

    if (auto *existing = table->findChild<RoundedTableStyler *>(QStringLiteral("__roundedTableStyler"),
                                                              Qt::FindDirectChildrenOnly)) {
        existing->updateOverlay();
        return existing;
    }

    return new RoundedTableStyler(table);
}

RoundedTableStyler::RoundedTableStyler(QTableView *table)
    : QObject(table), m_table(table) {
    setObjectName(QStringLiteral("__roundedTableStyler"));

    m_table->setAttribute(Qt::WA_StaticContents, false);
    m_table->setAttribute(Qt::WA_OpaquePaintEvent, false);
    m_table->setAttribute(Qt::WA_NoSystemBackground, false);

    m_table->setFrameShape(QFrame::NoFrame);
    m_table->setLineWidth(0);
    m_table->setMidLineWidth(0);
    m_table->setContentsMargins(1, 1, 1, 1);

    m_table->installEventFilter(this);
    for (QObject *child : m_table->children()) {
        if (child && child->isWidgetType()) {
            child->installEventFilter(this);
        }
    }

    updateOverlay();
}

bool RoundedTableStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_table) {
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
    } else if (watched && watched != m_overlay && watched->parent() == m_table) {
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

void RoundedTableStyler::updateOverlay() {
    if (!m_table || m_creatingOverlay) {
        return;
    }

    if (!m_overlay) {
        m_creatingOverlay = true;
        m_overlay = new RoundedTableOverlay(m_table);
        m_creatingOverlay = false;
    }

    if (m_overlay->geometry() != m_table->rect()) {
        m_overlay->setGeometry(m_table->rect());
    }
    if (!m_overlay->isVisible()) {
        m_overlay->show();
    }
    m_overlay->raise();
}
