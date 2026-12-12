/**
 * @file RoundedTextEditStyler.hpp
 * @brief Per-widget styler to remove QTextEdit's native border and apply configurable rounded corners.
 */

#ifndef ROUNDED_TEXTEDIT_STYLER_HPP
#define ROUNDED_TEXTEDIT_STYLER_HPP

#include <QColor>
#include <QFlags>
#include <QObject>
#include <QPointer>
#include <QTextEdit>

/**
 * @class RoundedTextEditStyler
 * @brief Applies borderless or bordered rounded corners to individual QTextEdit instances.
 */
class RoundedTextEditStyler final : public QObject {
    Q_OBJECT

public:
    enum Corner : unsigned {
        None            = 0x0,
        TopLeft         = 0x1,
        TopRight        = 0x2,
        BottomRight     = 0x4,
        BottomLeft      = 0x8,
        ThreeCornersTab = TopRight | BottomRight | BottomLeft,
        AllCorners      = TopLeft | TopRight | BottomRight | BottomLeft
    };
    Q_DECLARE_FLAGS(Corners, Corner)

    enum class ClipMode {
        Auto,    // Uses Mask inside QTabWidget (borderless) and Overlay elsewhere
        Overlay, // Smooth antialiased overlay (supports border and clean curves)
        Mask     // QRegion/QBitmap mask (never overwrites a parent QTabWidget border)
    };

    struct Options {
        bool border = false;
        qreal radius = 5.0;
        int padding = 2;
        Corners corners = AllCorners;
        ClipMode clipMode = ClipMode::Auto;
        QColor borderColor = QColor(); // Invalid = automatically resolved from light/dark palette
    };

    static RoundedTextEditStyler *apply(QTextEdit *edit, const Options &options);
    static RoundedTextEditStyler *applyInsideTab(QTextEdit *edit, qreal radius = 5.0,
                                                 Corners corners = ThreeCornersTab);
    static RoundedTextEditStyler *applyWithBorder(QTextEdit *edit, qreal radius = 5.0,
                                                  Corners corners = AllCorners,
                                                  const QColor &borderColor = QColor());

    void setOptions(const Options &options);
    [[nodiscard]] Options options() const { return m_options; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit RoundedTextEditStyler(QTextEdit *edit, const Options &options);
    void applyLayoutSetup();
    void updateGeometryAndMask();

    QPointer<QTextEdit> m_edit;
    QPointer<QWidget> m_overlay;
    Options m_options;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(RoundedTextEditStyler::Corners)

#endif
