/**
 * @file SlackBuildEnvDelegate.hpp
 * @brief Header for custom delegate displaying high-contrast placeholders in editable environment cells.
 */

#ifndef SLACKBUILDENVDELEGATE_HPP
#define SLACKBUILDENVDELEGATE_HPP

#include <QStyledItemDelegate>

/**
 * @class SlackBuildEnvDelegate
 * @brief Item delegate that renders an italic, high-contrast placeholder when an environment variable cell is empty.
 */
class SlackBuildEnvDelegate final : public QStyledItemDelegate {
    Q_OBJECT

public:
    explicit SlackBuildEnvDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
};

#endif
