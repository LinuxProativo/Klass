/**
 * @file SlackBuildEnvDelegate.cpp
 * @brief Implementation of SlackBuildEnvDelegate for empty cell placeholder rendering with selection contrast.
 */

#include <QApplication>
#include <QPainter>

#include <SlackBuildEnvDelegate.hpp>

/**
 * @brief Renders the cell text or an italic contrasting placeholder hint when the cell is empty.
 * @param painter Painter used for drawing.
 * @param option Style options for the item being painted.
 * @param index Model index identifying the cell.
 */
void SlackBuildEnvDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                                  const QModelIndex &index) const {
    if (const QString text = index.data(Qt::DisplayRole).toString().trimmed(); !text.isEmpty()) {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }

    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

    QColor placeholderColor;
    if (opt.state & QStyle::State_Selected) {
        placeholderColor = opt.palette.color(QPalette::HighlightedText);
        placeholderColor.setAlpha(170);
    } else {
        placeholderColor = opt.palette.color(QPalette::PlaceholderText);
        if (!placeholderColor.isValid() || placeholderColor.alpha() == 0) {
            placeholderColor = opt.palette.color(QPalette::Text);
            placeholderColor.setAlpha(110);
        }
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(placeholderColor);

    QFont italicFont = opt.font;
    italicFont.setItalic(true);
    painter->setFont(italicFont);

    const QRect textRect = opt.rect.adjusted(6, 0, -6, 0);
    painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, tr("Double-click to set variables..."));
    painter->restore();
}
