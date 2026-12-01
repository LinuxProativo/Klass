/**
 * @file CategoryFilterProxyModel.hpp
 * @brief Header for filtering and searching packages using CategoryFilterProxyModel.
 */

#ifndef CATEGORYFILTERPROXYMODEL_HPP
#define CATEGORYFILTERPROXYMODEL_HPP

#include <QSortFilterProxyModel>
#include <QString>

/**
 * @enum StatusFilter
 * @brief Identifies package visibility filters based on installation, rule, or pending state.
 */
enum class StatusFilter {
    All = 0,
    Installed,
    NotInstalled,
    Updatable,
    Excluded,
    Prioritized,
    Pending
};

/**
 * @class CategoryFilterProxyModel
 * @brief Filters rows by category and, optionally, by a free-text search term.
 */
class CategoryFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT

public:
    explicit CategoryFilterProxyModel(QObject *parent = nullptr);

    void setStatusFilter(StatusFilter filter);

    void setCategoryFilter(const QString &cat);

    void setSearchFilter(const QString &term);

    void setSkipNextSort(const bool skip) { skipNextSort = skip; }

    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

protected:
    [[nodiscard]] bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

    [[nodiscard]] bool lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const override;

private:
    QString category{}, search{};
    StatusFilter statusFilter{StatusFilter::All};
    bool skipNextSort{false};
};

#endif
