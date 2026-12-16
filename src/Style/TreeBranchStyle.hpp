/**
 * @file TreeBranchStyle.hpp
 * @brief Non-owning style wrapper for rendering crisp 1px branch lines, chevrons, and unified headers in QTreeView.
 */

#ifndef TREE_BRANCH_STYLE_HPP
#define TREE_BRANCH_STYLE_HPP

#include <QPointer>
#include <QStyle>

/**
 * @class TreeBranchStyle
 * @brief Style wrapper that renders custom tree branch lines, open-backed chevron indicators, and unified QHeaderView
 *        sections without taking ownership of the underlying application style.
 */
class TreeBranchStyle final : public QStyle {
    Q_OBJECT

public:
    explicit TreeBranchStyle(QStyle *baseStyle, QObject *parent = nullptr);

    void polish(QWidget *widget) override;

    void unpolish(QWidget *widget) override;

    void polish(QApplication *application) override;

    void unpolish(QApplication *application) override;

    void polish(QPalette &palette) override;

    [[nodiscard]] QRect itemTextRect(const QFontMetrics &fm, const QRect &r, int flags, bool enabled,
                                     const QString &text) const override;

    [[nodiscard]] QRect itemPixmapRect(const QRect &r, int flags, const QPixmap &pixmap) const override;

    void drawItemText(QPainter *painter, const QRect &rect, int flags, const QPalette &pal, bool enabled,
                      const QString &text, QPalette::ColorRole textRole = QPalette::NoRole) const override;

    void drawItemPixmap(QPainter *painter, const QRect &rect, int alignment, const QPixmap &pixmap) const override;

    [[nodiscard]] QPalette standardPalette() const override;

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget = nullptr) const override;

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget = nullptr) const override;

    [[nodiscard]] QRect subElementRect(SubElement subElement, const QStyleOption *option,
                                       const QWidget *widget = nullptr) const override;

    void drawComplexControl(ComplexControl cc, const QStyleOptionComplex *opt, QPainter *p,
                            const QWidget *widget = nullptr) const override;

    [[nodiscard]] SubControl hitTestComplexControl(ComplexControl cc, const QStyleOptionComplex *opt,
                                                     const QPoint &pt, const QWidget *widget = nullptr) const override;

    [[nodiscard]] QRect subControlRect(ComplexControl cc, const QStyleOptionComplex *opt, SubControl sc,
                                       const QWidget *widget = nullptr) const override;

    [[nodiscard]] int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr,
                                  const QWidget *widget = nullptr) const override;

    [[nodiscard]] QSize sizeFromContents(ContentsType ct, const QStyleOption *opt, const QSize &contentsSize,
                                         const QWidget *w = nullptr) const override;

    [[nodiscard]] int styleHint(StyleHint stylehint, const QStyleOption *opt = nullptr,
                                const QWidget *widget = nullptr,
                                QStyleHintReturn *returnData = nullptr) const override;

    [[nodiscard]] QPixmap standardPixmap(StandardPixmap standardPixmap, const QStyleOption *opt = nullptr,
                                         const QWidget *widget = nullptr) const override;

    [[nodiscard]] QIcon standardIcon(StandardPixmap standardIcon, const QStyleOption *option = nullptr,
                                     const QWidget *widget = nullptr) const override;

    [[nodiscard]] QPixmap generatedIconPixmap(QIcon::Mode iconMode, const QPixmap &pixmap,
                                              const QStyleOption *opt) const override;

    [[nodiscard]] int layoutSpacing(QSizePolicy::ControlType control1, QSizePolicy::ControlType control2,
                                    Qt::Orientation orientation, const QStyleOption *option = nullptr,
                                    const QWidget *widget = nullptr) const override;

private:
    [[nodiscard]] QStyle *baseStyle() const;

    void drawItemBackground(const QStyleOption *option, QPainter *painter, const QWidget *widget) const;

    QPointer<QStyle> base{};
};

#endif
