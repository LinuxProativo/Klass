/**
 * @file TextEditStyler.hpp
 * @brief Dedicated styler to apply a 1px border, 5px rounded corners, and inner padding to a QTextEdit.
 */

#ifndef TEXTEDIT_STYLER_HPP
#define TEXTEDIT_STYLER_HPP

#include <QPointer>
#include <QTextEdit>

#include <TextEditOverlay.hpp>

/**
 * @class TextEditStyler
 * @brief Applies a 5px rounded frame, corner clipping, and internal padding to an individual QTextEdit.
 */
class TextEditStyler final : public QObject {
    Q_OBJECT

public:
    static TextEditStyler *apply(QTextEdit *edit, qreal radius = 5.0, int padding = 2,
                                        const QColor &borderColor = QColor());

    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    explicit TextEditStyler(QTextEdit *edit, qreal radius, int padding, const QColor &borderColor);

    void applySelectionPalette();

    void updateOverlay();

    QPointer<QTextEdit> m_edit{};
    QPointer<TextEditOverlay> m_overlay{};
    qreal m_radius = 5.0;
    int m_padding = 2;
    QColor m_borderColor;
    bool m_creatingOverlay = false;
    bool m_updatingPalette = false;
};

#endif
