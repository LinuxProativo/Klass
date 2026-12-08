/**
 * @file IconContextMenu.cpp
 * @brief Implementation of IconContextMenu proxy style.
 */

#include <QFontMetrics>
#include <QPainter>
#include <QStyleOptionMenuItem>

#include <IconContextMenu.hpp>

namespace {
    constexpr int MENU_ICON_SIZE = 24;
    constexpr int MENU_H_MARGIN = 2;
    constexpr int MENU_ICON_TEXT_SPACING = 6;
    constexpr int MENU_V_PADDING = 0;
    constexpr int MENU_SHORTCUT_SPACING = 24;
    constexpr int MENU_ARROW_SIZE = 12;

    /**
     * @brief Checks whether a menu item option represents a standard, default, or submenu action.
     * @param menuItem Pointer to the menu item style option.
     * @return True if it is a regular action item rather than a separator or structural area.
     */
    bool isActionMenuItem(const QStyleOptionMenuItem *menuItem) {
        return menuItem &&
               (menuItem->menuItemType == QStyleOptionMenuItem::Normal ||
                menuItem->menuItemType == QStyleOptionMenuItem::DefaultItem ||
                menuItem->menuItemType == QStyleOptionMenuItem::SubMenu);
    }
}

/**
 * @brief Constructs an IconContextMenu proxy style with parent ownership.
 * @param parent Parent object responsible for the style lifetime.
 */
IconContextMenu::IconContextMenu(QObject *parent) {
    setParent(parent);
}

/**
 * @brief Overrides pixel metrics to force PM_SmallIconSize to 24px.
 * @param metric Style metric to query.
 * @param option Style option parameters.
 * @param widget Widget associated with the style request.
 * @return Metric size in pixels.
 */
int IconContextMenu::pixelMetric(const PixelMetric metric, const QStyleOption *option, const QWidget *widget) const {
    if (metric == PM_SmallIconSize)
        return MENU_ICON_SIZE;

    return QProxyStyle::pixelMetric(metric, option, widget);
}

/**
 * @brief Ensures menu item dimensions reserve enough room for 24px icons regardless of the active theme.
 * @param type Contents type queried by Qt.
 * @param option Style option parameters for the item.
 * @param size Base content size computed by the widget.
 * @param widget Associated menu widget.
 * @return Adjusted content size.
 */
QSize IconContextMenu::sizeFromContents(const ContentsType type, const QStyleOption *option, const QSize &size,
                                        const QWidget *widget) const {
    QSize s = QProxyStyle::sizeFromContents(type, option, size, widget);

    if (type == CT_MenuItem) {
        if (const auto *menuItem = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
            isActionMenuItem(menuItem)) {
            const QFontMetrics fm(menuItem->font);
            QString mainText = menuItem->text;
            QString shortcutText;

            if (const qsizetype tabIdx = mainText.indexOf(u'\t'); tabIdx != -1) {
                shortcutText = mainText.mid(tabIdx + 1);
                mainText = mainText.left(tabIdx);
            }

            const int iconCol = qMax(menuItem->maxIconWidth, !menuItem->icon.isNull() ? MENU_ICON_SIZE : 0);
            int minWidth = MENU_H_MARGIN * 2 + fm.size(Qt::TextShowMnemonic, mainText).width();
            if (iconCol > 0)
                minWidth += iconCol + MENU_ICON_TEXT_SPACING;
            if (!shortcutText.isEmpty())
                minWidth += MENU_SHORTCUT_SPACING + fm.horizontalAdvance(shortcutText);
            if (menuItem->menuItemType == QStyleOptionMenuItem::SubMenu)
                minWidth += MENU_ARROW_SIZE + MENU_H_MARGIN;

            s.setWidth(qMax(s.width(), minWidth));
            s.setHeight(qMax(s.height(), qMax(MENU_ICON_SIZE, fm.height()) + MENU_V_PADDING * 2));
        }
    }

    return s;
}

/**
 * @brief Renders menu items using the native theme background while enforcing 24px icon sizing.
 * @param element Control element to render.
 * @param option Style option parameters.
 * @param painter Painter used for rendering.
 * @param widget Associated menu widget.
 */
void IconContextMenu::drawControl(const ControlElement element, const QStyleOption *option, QPainter *painter,
                                  const QWidget *widget) const {
    if (element == CE_MenuItem) {
        if (const auto *menuItem = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
            isActionMenuItem(menuItem)) {
            QStyleOptionMenuItem bgOpt(*menuItem);
            bgOpt.text.clear();
            bgOpt.icon = QIcon();
            bgOpt.checked = false;
            bgOpt.menuHasCheckableItems = false;
            bgOpt.maxIconWidth = 0;
            bgOpt.menuItemType = QStyleOptionMenuItem::Normal;
            QProxyStyle::drawControl(element, &bgOpt, painter, widget);

            const QRect contentRect = menuItem->rect.adjusted(MENU_H_MARGIN, 0, -MENU_H_MARGIN, 0);
            const int iconCol = qMax(menuItem->maxIconWidth, !menuItem->icon.isNull() ? MENU_ICON_SIZE : 0);

            if (!menuItem->icon.isNull()) {
                const QIcon::Mode mode = !(menuItem->state & State_Enabled) ? QIcon::Disabled
                                         : menuItem->state & State_Selected ? QIcon::Active
                                         : QIcon::Normal;
                const QIcon::State iconState = menuItem->checked ? QIcon::On : QIcon::Off;

                QRect iconRect(contentRect.left() + (iconCol - MENU_ICON_SIZE) / 2,
                               contentRect.top() + (contentRect.height() - MENU_ICON_SIZE) / 2,
                               MENU_ICON_SIZE, MENU_ICON_SIZE);
                iconRect = visualRect(menuItem->direction, menuItem->rect, iconRect);
                menuItem->icon.paint(painter, iconRect, Qt::AlignCenter, mode, iconState);
            } else if (menuItem->checkType != QStyleOptionMenuItem::NotCheckable && menuItem->checked) {
                QRect checkRect(contentRect.left(),
                                contentRect.top() + (contentRect.height() - 16) / 2,
                                qMax(iconCol, 16), 16);
                checkRect = visualRect(menuItem->direction, menuItem->rect, checkRect);
                QStyleOption checkOpt(*menuItem);
                checkOpt.rect = checkRect;
                QProxyStyle::drawPrimitive(PE_IndicatorMenuCheckMark, &checkOpt, painter, widget);
            }

            const int textOffset = iconCol > 0 ? (iconCol + MENU_ICON_TEXT_SPACING) : 0;
            const int arrowSpace = menuItem->menuItemType == QStyleOptionMenuItem::SubMenu
                                       ? MENU_ARROW_SIZE + MENU_H_MARGIN
                                       : 0;
            QRect textRect = contentRect.adjusted(textOffset, 0, -arrowSpace, 0);
            textRect = visualRect(menuItem->direction, menuItem->rect, textRect);

            QString mainText = menuItem->text;
            QString shortcutText;
            if (const qsizetype tabIdx = mainText.indexOf(u'\t'); tabIdx != -1) {
                shortcutText = mainText.mid(tabIdx + 1);
                mainText = mainText.left(tabIdx);
            }

            const bool enabled = menuItem->state & State_Enabled;
            const bool selected = (menuItem->state & State_Selected) && enabled;
            QPalette::ColorRole textRole = QPalette::Text;
            if (selected && menuItem->palette.color(QPalette::Active, QPalette::Highlight).alpha() >= 128)
                textRole = QPalette::HighlightedText;

            const int mnemonicFlag = proxy()->styleHint(SH_UnderlineShortcut, menuItem, widget)
                                         ? Qt::TextShowMnemonic
                                         : Qt::TextHideMnemonic;

            painter->save();
            painter->setFont(menuItem->font);
            drawItemText(painter, textRect, Qt::AlignVCenter | Qt::AlignLeft | mnemonicFlag,
                         menuItem->palette, enabled, mainText, textRole);

            if (!shortcutText.isEmpty()) {
                drawItemText(painter, textRect, Qt::AlignVCenter | Qt::AlignRight,
                             menuItem->palette, enabled, shortcutText, textRole);
            }
            painter->restore();

            if (menuItem->menuItemType == QStyleOptionMenuItem::SubMenu) {
                QRect arrowRect(contentRect.right() - MENU_ARROW_SIZE,
                                contentRect.top() + (contentRect.height() - MENU_ARROW_SIZE) / 2,
                                MENU_ARROW_SIZE, MENU_ARROW_SIZE);
                arrowRect = visualRect(menuItem->direction, menuItem->rect, arrowRect);
                QStyleOption arrowOpt(*menuItem);
                arrowOpt.rect = arrowRect;
                const PrimitiveElement arrow = menuItem->direction == Qt::RightToLeft
                                                   ? PE_IndicatorArrowLeft
                                                   : PE_IndicatorArrowRight;
                QProxyStyle::drawPrimitive(arrow, &arrowOpt, painter, widget);
            }
            return;
        }
    }

    QProxyStyle::drawControl(element, option, painter, widget);
}