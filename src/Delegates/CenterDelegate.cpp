/**
 * @file CenterDelegate.cpp
 * @brief Implementation of the CenterDelegate class for custom cell alignment and glyph styling.
 */

#include <QApplication>
#include <QPainter>

#include <CenterDelegate.hpp>
#include <RepositoryTabUtils.hpp>
#include <SlackwareDefines.hpp>
#include <StatusIcons.hpp>

/**
 * @brief Renders the item using a customized layout option, font size, and color palette based on text content.
 * @param painter The painter object used to draw the item.
 * @param option The style options for the item being rendered.
 * @param index The model index identifying the item in the table.
 */
void CenterDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    const auto icon = index.data(Qt::DecorationRole).value<QIcon>();
    if (icon.isNull()) {
        QStyledItemDelegate::paint(painter, opt, index);
        return;
    }

    const QSize size = icon.actualSize(opt.rect.size());

    const QRect iconRect(
        opt.rect.left() + (opt.rect.width() - size.width()) / 2,
        opt.rect.top() + (opt.rect.height() - size.height()) / 2,
        size.width(),
        size.height()
    );

    const bool isPrioritized = index.data(Qt::UserRole + 3).toBool();
    const int packageStatusVal = index.model()->data(index, RepositoryTabUtils::PackageStatusRole).toInt();
    const auto status = static_cast<PkgStatus>(packageStatusVal);
    const bool isBaseState = status == PkgStatus::Installed || status == PkgStatus::Available;
    const bool isExcluded = status == PkgStatus::Excluded;
    const bool isInstalled = index.siblingAtColumn(1).data(Qt::UserRole + 1).toBool();

    QColor targetColor{};
    bool applyColor = false;

    if (isPrioritized && isBaseState) {
        targetColor = QColor(COLOR_PURPLE);
        applyColor = true;
    } else if (isExcluded && !isInstalled) {
        QColor unselect = opt.palette.color(QPalette::Text);
        unselect.setAlpha(100);
        targetColor = unselect;
        applyColor = true;
    }

    QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

    if (applyColor) {
        QPixmap pixmap = icon.pixmap(size, QIcon::Normal, QIcon::On);
        QPainter pixmapPainter(&pixmap);
        pixmapPainter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        pixmapPainter.fillRect(pixmap.rect(), targetColor);
        pixmapPainter.end();
        painter->drawPixmap(iconRect, pixmap);
    } else {
        icon.paint(painter, iconRect, Qt::AlignCenter);
    }
}
