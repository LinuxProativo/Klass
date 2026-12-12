/**
 * @file RoundedTreeStyler.cpp
 * @brief Implementation of RoundedTreeStyler.
 */

#include "RoundedTreeStyler.hpp"

#include <QBitmap>
#include <QChildEvent>
#include <QEvent>
#include <QMetaObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QTabWidget>
#include <QWidget>

namespace {

QPainterPath buildRoundedPath(const QRectF &r, const qreal radius, const RoundedTreeStyler::Corners corners) {
    QPainterPath path;
    const qreal rad = qMin(radius, qMin(r.width(), r.height()) * 0.5);
    const qreal l = r.left();
    const qreal t = r.top();
    const qreal ri = r.right();
    const qreal b = r.bottom();

    if (rad <= 0.0 || corners == RoundedTreeStyler::None) {
        path.addRect(r);
        return path;
    }

    if (corners.testFlag(RoundedTreeStyler::TopLeft)) {
        path.moveTo(l, t + rad);
        path.quadTo(l, t, l + rad, t);
    } else {
        path.moveTo(l, t);
    }

    if (corners.testFlag(RoundedTreeStyler::TopRight)) {
        path.lineTo(ri - rad, t);
        path.quadTo(ri, t, ri, t + rad);
    } else {
        path.lineTo(ri, t);
    }

    if (corners.testFlag(RoundedTreeStyler::BottomRight)) {
        path.lineTo(ri, b - rad);
        path.quadTo(ri, b, ri - rad, b);
    } else {
        path.lineTo(ri, b);
    }

    if (corners.testFlag(RoundedTreeStyler::BottomLeft)) {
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

class RoundedTreeOverlay final : public QWidget {
public:
    explicit RoundedTreeOverlay(QWidget *parent, const RoundedTreeStyler::Options &options)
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

    void setOptions(const RoundedTreeStyler::Options &options) {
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
    RoundedTreeStyler::Options m_options;
};

} // namespace

RoundedTreeStyler *RoundedTreeStyler::apply(QTreeView *tree, const Options &options) {
    if (!tree) {
        return nullptr;
    }

    if (auto *existing = tree->findChild<RoundedTreeStyler *>(QStringLiteral("__roundedTreeStyler"),
                                                             Qt::FindDirectChildrenOnly)) {
        existing->setOptions(options);
        return existing;
    }

    return new RoundedTreeStyler(tree, options);
}

RoundedTreeStyler *RoundedTreeStyler::applyInsideTab(QTreeView *tree, const qreal radius, const Corners corners) {
    Options opt;
    opt.border = false;
    opt.radius = radius;
    opt.corners = corners;
    opt.clipMode = ClipMode::Auto;
    return apply(tree, opt);
}

RoundedTreeStyler *RoundedTreeStyler::applyWithBorder(QTreeView *tree, const qreal radius, const Corners corners,
                                                      const QColor &borderColor) {
    Options opt;
    opt.border = true;
    opt.radius = radius;
    opt.corners = corners;
    opt.clipMode = ClipMode::Overlay;
    opt.borderColor = borderColor;
    return apply(tree, opt);
}

RoundedTreeStyler::RoundedTreeStyler(QTreeView *tree, const Options &options)
    : QObject(tree), m_tree(tree), m_options(options) {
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

    m_tree->installEventFilter(this);
    for (QObject *child : m_tree->children()) {
        if (child && child->isWidgetType()) {
            child->installEventFilter(this);
        }
    }

    applyLayoutSetup();
    updateGeometryAndMask();
}

void RoundedTreeStyler::setOptions(const Options &options) {
    m_options = options;
    applyLayoutSetup();
    updateGeometryAndMask();
}

bool RoundedTreeStyler::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_tree) {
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
                    child && child != m_overlay && !dynamic_cast<RoundedTreeOverlay *>(child)) {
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
    } else if (watched && watched != m_overlay && watched->parent() == m_tree) {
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

void RoundedTreeStyler::applyLayoutSetup() {
    if (!m_tree) {
        return;
    }
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setLineWidth(0);
    m_tree->setMidLineWidth(0);
    m_tree->setProperty("__hasRoundedBorderOverlay", m_options.border);

    if (m_options.border) {
        m_tree->setContentsMargins(1, 1, 1, 1);
    } else {
        m_tree->setContentsMargins(0, 0, 0, 0);
    }
}

void RoundedTreeStyler::updateGeometryAndMask() {
    if (!m_tree) {
        return;
    }

    bool useMask = false;
    if (m_options.clipMode == ClipMode::Mask) {
        useMask = true;
    } else if (m_options.clipMode == ClipMode::Auto) {
        useMask = !m_options.border && isInsideTabWidget(m_tree);
    }

    if (useMask) {
        if (m_overlay) {
            m_overlay->hide();
        }
        if (!m_tree->size().isEmpty()) {
            QBitmap bmp(m_tree->size());
            bmp.fill(Qt::color0);
            QPainter p(&bmp);
            p.setRenderHint(QPainter::Antialiasing, false);
            p.fillPath(buildRoundedPath(QRectF(0, 0, m_tree->width(), m_tree->height()),
                                        m_options.radius, m_options.corners),
                       Qt::color1);
            p.end();
            m_tree->setMask(QRegion(bmp));
        }
        return;
    }

    m_tree->clearMask();
    if (!m_overlay) {
        m_overlay = new RoundedTreeOverlay(m_tree, m_options);
    } else if (auto *overlay = static_cast<RoundedTreeOverlay *>(m_overlay.data())) {
        overlay->setOptions(m_options);
    }

    if (m_overlay->geometry() != m_tree->rect()) {
        m_overlay->setGeometry(m_tree->rect());
    }
    if (!m_overlay->isVisible()) {
        m_overlay->show();
    }
    m_overlay->raise();
}
