/**
 * @file RoundedTextEditStyler.cpp
 * @brief Implementation of RoundedTextEditStyler.
 */

#include "RoundedTextEditStyler.hpp"

#include <QAbstractScrollArea>
#include <QBitmap>
#include <QMetaObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QTabWidget>
#include <QWidget>

namespace {
    struct ScrollAreaMarginAccessor : QAbstractScrollArea {
        static void setMargins(QAbstractScrollArea *area, const int l, const int t, const int r, const int b) {
            constexpr auto fn = static_cast<void (QAbstractScrollArea::*)(int, int, int, int)>(
                &ScrollAreaMarginAccessor::setViewportMargins);
            (area->*fn)(l, t, r, b);
        }
    };

    QPainterPath buildRoundedPath(const QRectF &r, const qreal radius, const RoundedTextEditStyler::Corners corners) {
        QPainterPath path;
        const qreal rad = qMin(radius, qMin(r.width(), r.height()) * 0.5);
        const qreal l = r.left();
        const qreal t = r.top();
        const qreal ri = r.right();
        const qreal b = r.bottom();

        if (rad <= 0.0 || corners == RoundedTextEditStyler::None) {
            path.addRect(r);
            return path;
        }

        if (corners.testFlag(RoundedTextEditStyler::TopLeft)) {
            path.moveTo(l, t + rad);
            path.quadTo(l, t, l + rad, t);
        } else {
            path.moveTo(l, t);
        }

        if (corners.testFlag(RoundedTextEditStyler::TopRight)) {
            path.lineTo(ri - rad, t);
            path.quadTo(ri, t, ri, t + rad);
        } else {
            path.lineTo(ri, t);
        }

        if (corners.testFlag(RoundedTextEditStyler::BottomRight)) {
            path.lineTo(ri, b - rad);
            path.quadTo(ri, b, ri - rad, b);
        } else {
            path.lineTo(ri, b);
        }

        if (corners.testFlag(RoundedTextEditStyler::BottomLeft)) {
            path.lineTo(l + rad, b);
            path.quadTo(l, b, l, b - rad);
        } else {
            path.lineTo(l, b);
        }

        path.closeSubpath();
        return path;
    }

    bool isInsideTabWidget(const QWidget *w) {
        const QWidget *p = w ? w->parentWidget() : nullptr;
        for (int depth = 0; p && depth < 5; ++depth, p = p->parentWidget()) {
            if (qobject_cast<const QTabWidget *>(p)) {
                return true;
            }
        }
        return false;
    }

    class RoundedTextEditOverlay final : public QWidget {
    public:
        explicit RoundedTextEditOverlay(QWidget *parent, const RoundedTextEditStyler::Options &options)
            : QWidget(parent), m_options(options) {
            setAttribute(Qt::WA_TransparentForMouseEvents, true);
            setAttribute(Qt::WA_NoSystemBackground, true);
            setFocusPolicy(Qt::NoFocus);
            if (parent) {
                setGeometry(parent->rect());
            }
            show();
            raise();
        }

        void setOptions(const RoundedTextEditStyler::Options &options) {
            m_options = options;
            update();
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

            const QRectF fullRect(rect());
            const QRectF targetRect = m_options.border
                                          ? fullRect.adjusted(0.5, 0.5, -0.5, -0.5)
                                          : fullRect;

            QPainterPath outer;
            outer.addRect(fullRect);

            const QPainterPath inner = buildRoundedPath(targetRect, m_options.radius, m_options.corners);
            painter.fillPath(outer.subtracted(inner), bg);

            if (m_options.border) {
                QColor strokeColor = m_options.borderColor;
                if (!strokeColor.isValid()) {
                    strokeColor = (bg.lightness() < 128)
                                      ? QColor(255, 255, 255, 70)
                                      : QColor(0, 0, 0, 70);
                }
                QPen pen(strokeColor, 1.0);
                pen.setCapStyle(Qt::FlatCap);
                pen.setJoinStyle(Qt::MiterJoin);
                painter.strokePath(inner, pen);
            }
        }

    private:
        RoundedTextEditStyler::Options m_options;
    };
} // namespace

RoundedTextEditStyler *RoundedTextEditStyler::apply(QTextEdit *edit, const Options &options) {
    if (!edit) {
        return nullptr;
    }

    if (auto *existing = edit->findChild<RoundedTextEditStyler *>(QStringLiteral("__roundedTextEditStyler"),
                                                                  Qt::FindDirectChildrenOnly)) {
        existing->setOptions(options);
        return existing;
    }

    return new RoundedTextEditStyler(edit, options);
}

RoundedTextEditStyler *
RoundedTextEditStyler::applyInsideTab(QTextEdit *edit, const qreal radius, const Corners corners) {
    Options opt;
    opt.border = false;
    opt.radius = radius;
    opt.corners = corners;
    opt.clipMode = ClipMode::Auto;
    return apply(edit, opt);
}

RoundedTextEditStyler *RoundedTextEditStyler::applyWithBorder(QTextEdit *edit, const qreal radius,
                                                              const Corners corners,
                                                              const QColor &borderColor) {
    Options opt;
    opt.border = true;
    opt.radius = radius;
    opt.corners = corners;
    opt.clipMode = ClipMode::Overlay;
    opt.borderColor = borderColor;
    return apply(edit, opt);
}

RoundedTextEditStyler::RoundedTextEditStyler(QTextEdit *edit, const Options &options)
    : QObject(edit), m_edit(edit), m_options(options) {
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

    m_edit->installEventFilter(this);
    for (QObject *child: m_edit->children()) {
        if (child && child->isWidgetType()) {
            child->installEventFilter(this);
        }
    }

    applyLayoutSetup();
    updateGeometryAndMask();
}

void RoundedTextEditStyler::setOptions(const Options &options) {
    m_options = options;
    applyLayoutSetup();
    updateGeometryAndMask();
}

bool RoundedTextEditStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_edit) {
        switch (event->type()) {
            case QEvent::Resize:
            case QEvent::Show:
            case QEvent::LayoutRequest:
            case QEvent::ParentChange:
            case QEvent::PaletteChange:
            case QEvent::ZOrderChange:
                updateGeometryAndMask();
                if (m_overlay && m_overlay->isVisible()) {
                    m_overlay->update();
                }
                break;
            case QEvent::ChildAdded:
                if (QObject *child = static_cast<QChildEvent *>(event)->child();
                    child && child != m_overlay && !dynamic_cast<RoundedTextEditOverlay *>(child)) {
                    if (child->isWidgetType()) {
                        child->installEventFilter(this);
                    }
                    if (m_overlay && m_overlay->isVisible()) {
                        m_overlay->raise();
                        m_overlay->update();
                    }
                }
                break;
            default:
                break;
        }
    } else if (watched && watched != m_overlay && watched->parent() == m_edit) {
        switch (event->type()) {
            case QEvent::Show:
            case QEvent::Hide:
            case QEvent::Resize:
            case QEvent::ZOrderChange:
                if (m_overlay && m_overlay->isVisible()) {
                    m_overlay->raise();
                    m_overlay->update();
                    QMetaObject::invokeMethod(this, [this] {
                        updateGeometryAndMask();
                        if (m_overlay && m_overlay->isVisible()) {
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

void RoundedTextEditStyler::applyLayoutSetup() const {
    if (!m_edit) {
        return;
    }
    m_edit->setFrameShape(QFrame::NoFrame);
    m_edit->setLineWidth(0);
    m_edit->setMidLineWidth(0);
    m_edit->setProperty("__hasRoundedBorderOverlay", m_options.border);

    if (m_options.border) {
        m_edit->setContentsMargins(1, 1, 1, 1);
    } else {
        m_edit->setContentsMargins(0, 0, 0, 0);
    }

    const int pad = qMax(0, m_options.padding);
    ScrollAreaMarginAccessor::setMargins(m_edit, pad, pad, pad, pad);
}

void RoundedTextEditStyler::updateGeometryAndMask() {
    if (!m_edit) {
        return;
    }

    bool useMask = false;
    if (m_options.clipMode == ClipMode::Mask) {
        useMask = true;
    } else if (m_options.clipMode == ClipMode::Auto) {
        useMask = !m_options.border && isInsideTabWidget(m_edit);
    }

    if (useMask) {
        if (m_overlay) {
            m_overlay->hide();
        }
        if (!m_edit->size().isEmpty()) {
            QBitmap bmp(m_edit->size());
            bmp.fill(Qt::color0);
            QPainter p(&bmp);
            p.setRenderHint(QPainter::Antialiasing, false);
            p.fillPath(buildRoundedPath(QRectF(0, 0, m_edit->width(), m_edit->height()),
                                        m_options.radius, m_options.corners),
                       Qt::color1);
            p.end();
            m_edit->setMask(QRegion(bmp));
        }
        return;
    }

    m_edit->clearMask();
    if (!m_overlay) {
        m_overlay = new RoundedTextEditOverlay(m_edit, m_options);
    } else if (auto *overlay = static_cast<RoundedTextEditOverlay *>(m_overlay.data())) {
        overlay->setOptions(m_options);
    }

    if (m_overlay->geometry() != m_edit->rect()) {
        m_overlay->setGeometry(m_edit->rect());
    }
    if (!m_overlay->isVisible()) {
        m_overlay->show();
    }
    m_overlay->raise();
}
