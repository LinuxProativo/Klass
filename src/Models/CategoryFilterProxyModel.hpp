/**
 * @file CategoryFilterProxyModel.hpp
 * @brief Header for filtering and searching packages using CategoryFilterProxyModel.
 */

#ifndef CATEGORYFILTERPROXYMODEL_HPP
#define CATEGORYFILTERPROXYMODEL_HPP

#include <QSortFilterProxyModel>
#include <QString>

/**
 * @class CategoryFilterProxyModel
 * @brief Filters rows by category and, optionally, by a free-text search term.
 */
class CategoryFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT

public:
    explicit CategoryFilterProxyModel(QObject *parent = nullptr);

    void setCategoryFilter(const QString &cat);

    void setSearchFilter(const QString &term);

    void setSkipNextSort(const bool skip) { skipNextSort = skip; }

    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

protected:
    [[nodiscard]] bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString category{}, search{};
    bool skipNextSort{false};
};

#endif
