/**
 * @file VersionComboBoxDelegate.cpp
 * @brief Implementation of a custom delegate for selecting versions and indicating updates within Qt view cells.
 */

#include <QAbstractItemView>
#include <QApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>

#include <DefaultPath.hpp>
#include <Packages.hpp>
#include <VersionComboBoxDelegate.hpp>

inline constexpr int margin = 5;
inline constexpr int height = 6;
inline constexpr int iconSize = 16;

/**
 * @brief Constructs a VersionComboBoxDelegate object.
 * @param parent The parent object in the Qt object hierarchy for memory management.
 */
VersionComboBoxDelegate::VersionComboBoxDelegate(QObject *parent) : QStyledItemDelegate(parent) {
    updateIcon = QIcon(DefaultPath::defaultPath("icons/available.svg"));
}

/**
 * @brief Returns expanded size hint accounting for update icon and optional dropdown button.
 * @param option Style options for the item.
 * @param index Model index identifying the item.
 * @return Adjusted size hint.
 */
QSize VersionComboBoxDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const {
    QSize sz = QStyledItemDelegate::sizeHint(option, index);

    const auto pkgList = index.data(Qt::UserRole + 4).value<QList<const PkgInfo *> >();
    const bool hasDropdown = pkgList.size() > 1;
    const bool hasUpdate = index.data(Qt::UserRole + 2).toBool();

    if (hasUpdate)
        sz.rwidth() += margin + iconSize;
    if (hasDropdown)
        sz.rwidth() += margin + qMax(height, sz.height() - margin * 2) + margin;

    return sz;
}

/**
 * @brief Renders the visual appearance of the view item.
 * @param painter The QPainter object used to draw the UI elements.
 * @param option The current style and geometry options for the item being rendered.
 * @param index The model index identifying the specific item data.
 */
void VersionComboBoxDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const {
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);

    const auto pkgList = index.data(Qt::UserRole + 4).value<QList<const PkgInfo *> >();
    const bool hasDropdown = pkgList.size() > 1;
    const bool hasUpdate = index.data(Qt::UserRole + 2).toBool();

    if (hasDropdown || hasUpdate) {
        painter->save();

        QStyle *style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, painter, opt.widget);

        int rightLimit = opt.rect.right() - margin;
        if (hasDropdown) {
            const int buttonSize = qMax(height, opt.rect.height() - margin * 2);

            const QRect buttonRect(
                opt.rect.x() + opt.rect.width() - margin - buttonSize,
                opt.rect.y() + margin,
                buttonSize, buttonSize
            );

            QStyleOptionButton buttonOpt;
            buttonOpt.rect = buttonRect;
            buttonOpt.state = QStyle::State_Enabled | QStyle::State_Raised;
            style->drawPrimitive(QStyle::PE_PanelButtonCommand, &buttonOpt, painter, opt.widget);

            QStyleOptionComboBox boxOption;
            boxOption.rect = buttonRect;
            boxOption.state = opt.state | QStyle::State_Enabled;
            style->drawPrimitive(QStyle::PE_IndicatorArrowDown, &boxOption, painter, opt.widget);

            rightLimit = buttonRect.left() - margin;
        }

        int textLeftOffset = 3;
        if (hasUpdate) {
            const QRect iconRect(opt.rect.x() + margin, opt.rect.y() + (opt.rect.height() - iconSize) / 2,
                                 iconSize, iconSize);

            updateIcon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::On);
            textLeftOffset = margin + iconSize + (margin / 2);
        }

        QRect textRect = opt.rect.adjusted(textLeftOffset, 0, 0, 0);
        textRect.setRight(rightLimit);

        QPalette::ColorRole textRole = QPalette::Text;
        if ((opt.state & QStyle::State_Selected) &&
            opt.palette.color(QPalette::Active, QPalette::Highlight).alpha() >= 128) {
            textRole = QPalette::HighlightedText;
        }

        style->drawItemText(painter, textRect, Qt::AlignVCenter | Qt::AlignLeft, opt.palette,
                            opt.state.testFlag(QStyle::State_Enabled), opt.text, textRole);

        painter->restore();
    } else {
        QStyledItemDelegate::paint(painter, option, index);
    }
}

/**
 * @brief Handles user interaction events on the item to trigger version switching.
 * @param event The Qt event received by the delegate (e.g., mouse click).
 * @param model The pointer to the data model associated with the view.
 * @param option The style and geometry configuration of the interacted item.
 * @param index The model index of the item that received the event.
 * @return True if the event was completely handled and should not propagate further; false otherwise.
 */
bool VersionComboBoxDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                                          const QModelIndex &index) {
    if (event->type() == QEvent::MouseButtonPress) {
        if (const auto *mouseEvent = dynamic_cast<const QMouseEvent *>(event);
            mouseEvent && mouseEvent->button() == Qt::LeftButton) {
            const auto varPkgs = index.data(Qt::UserRole + 4);

            if (const auto pkgList = varPkgs.value<QList<const PkgInfo *> >(); pkgList.size() > 1) {
                const int buttonSize = qMax(height, option.rect.height() - margin * 2);

                const QRect buttonRect(
                    option.rect.x() + option.rect.width() - margin - buttonSize,
                    option.rect.y() + margin,
                    buttonSize, buttonSize
                );

                if (buttonRect.contains(mouseEvent->pos())) {
                    auto *pw = const_cast<QWidget *>(option.widget);

                    if (auto *view = qobject_cast<QAbstractItemView *>(const_cast<QWidget *>(option.widget)))
                        view->setCurrentIndex(index);

                    const QString currentVersion = index.data(Qt::DisplayRole).toString();

                    QMenu menu(pw);
                    for (int i = 0; i < pkgList.size(); ++i) {
                        QAction *action = menu.addAction(pkgList.at(i)->version);
                        action->setData(i);

                        if (pkgList.at(i)->version == currentVersion) {
                            action->setCheckable(true);
                            action->setChecked(true);
                        }
                    }

                    menu.adjustSize();

                    QPoint globalPos = QCursor::pos();

                    if (pw) {
                        const QPoint buttonBottomRight(buttonRect.x() + buttonRect.width(),
                                                       buttonRect.y() + buttonRect.height());

                        globalPos = pw->mapToGlobal(buttonBottomRight);
                        globalPos.setX(globalPos.x() - menu.sizeHint().width() - buttonRect.width());
                        globalPos.setY(globalPos.y() + 3);
                    }

                    const QAction *selectedAction = menu.exec(globalPos);

                    if (selectedAction && selectedAction->text() != currentVersion) {
                        const int selectedIdx = selectedAction->data().toInt();
                        emit versionChanged(index, selectedIdx);
                    }

                    return true;
                }
            }
        }
    }

    return QStyledItemDelegate::editorEvent(event, model, option, index);
}
