/**
 * @file TreeItemDelegate.hpp
 * @brief Header for custom QTreeView item padding delegate.
 */

#ifndef TREEITEMDELEGATE_HPP
#define TREEITEMDELEGATE_HPP

#include <QPointer>
#include <QStyledItemDelegate>
#include <QTreeView>

/**
 * @class TreeItemDelegate
 * @brief Applies horizontal and vertical breathing room to tree items while preserving full-row selection painting.
 */
class TreeItemDelegate final : public QStyledItemDelegate {
    Q_OBJECT

public:
    explicit TreeItemDelegate(QTreeView *tree, int padding = 6, QObject *parent = nullptr);

    void setPadding(const int padding) { m_padding = qMax(0, padding); }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    QPointer<QTreeView> m_tree{};
    int m_padding{6};
};

#endif