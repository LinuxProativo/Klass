/**
 * @file CategoryFilterProxyModel.cpp
 * @brief Implementation of the CategoryFilterProxyModel class for model filtering logic.
 */

#include <CategoryFilterProxyModel.hpp>
#include <QtGlobal>

/**
 * @brief Constructs a CategoryFilterProxyModel instance.
 * @param parent Optional parent QObject for lifetime management.
 */
CategoryFilterProxyModel::CategoryFilterProxyModel(QObject *parent) : QSortFilterProxyModel(parent) {}

/**
 * @brief Sets the active category filter string.
 * @param cat Category name to filter by.
 */
void CategoryFilterProxyModel::setCategoryFilter(const QString &cat) {
    if (category == cat)
        return;

#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    category = cat;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    category = cat;
    invalidateFilter();
#endif
}

/**
 * @brief Sets the active free-text search term filter.
 * @param term Search term to match against name and description.
 */
void CategoryFilterProxyModel::setSearchFilter(const QString &term) {
    if (search == term)
        return;

#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    search = term;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    search = term;
    invalidateFilter();
#endif
}

/**
 * @brief Determines whether a row in the source model should be included in the proxy model.
 * @param sourceRow Row index in the source model.
 * @param sourceParent Parent index in the source model.
 * @return True if the row satisfies category and search criteria, false otherwise.
 */
bool CategoryFilterProxyModel::filterAcceptsRow(const int sourceRow, const QModelIndex &sourceParent) const {
    if (!category.isEmpty() && category != tr("Overview")) {
        const QModelIndex catIndex = sourceModel()->index(sourceRow, 1, sourceParent);
        if (const QString rowCat = catIndex.data(Qt::UserRole).toString(); rowCat != category)
            return false;
    }

    if (!search.isEmpty()) {
        const QModelIndex nameIndex = sourceModel()->index(sourceRow, 1, sourceParent);
        const QModelIndex descIndex = sourceModel()->index(sourceRow, 3, sourceParent);
        const bool nameHit = nameIndex.data(Qt::DisplayRole).toString().contains(search, Qt::CaseInsensitive);
        const bool descHit = descIndex.data(Qt::DisplayRole).toString().contains(search, Qt::CaseInsensitive);
        if (!nameHit && !descHit)
            return false;
    }

    return true;
}

/**
 * @brief Sorts the proxy model unless skipped because source rows are already pre-sorted.
 * @param column Column index to sort.
 * @param order Sort order.
 */
void CategoryFilterProxyModel::sort(const int column, const Qt::SortOrder order) {
    if (skipNextSort) {
        skipNextSort = false;
        return;
    }
    QSortFilterProxyModel::sort(column, order);
}

/**
 * @brief Compares rows using status metadata when sorting by the status column.
 * @param sourceLeft Left source model index.
 * @param sourceRight Right source model index.
 * @return True if sourceLeft should precede sourceRight.
 */
bool CategoryFilterProxyModel::lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const {
    if (sourceLeft.column() == 0 && sourceRight.column() == 0) {
        const int leftStatus = sourceLeft.data(RepositoryTabUtils::PackageStatusRole).toInt();
        const int rightStatus = sourceRight.data(RepositoryTabUtils::PackageStatusRole).toInt();
        if (leftStatus != rightStatus)
            return leftStatus < rightStatus;

        const bool leftPrioritized = sourceLeft.data(Qt::UserRole + 3).toBool();
        const bool rightPrioritized = sourceRight.data(Qt::UserRole + 3).toBool();
        if (leftPrioritized != rightPrioritized)
            return leftPrioritized < rightPrioritized;

        const QString leftName = sourceLeft.siblingAtColumn(1).data(Qt::DisplayRole).toString();
        const QString rightName = sourceRight.siblingAtColumn(1).data(Qt::DisplayRole).toString();
        const int cmp = QString::compare(leftName, rightName, Qt::CaseSensitive);
        return sortOrder() == Qt::DescendingOrder ? cmp > 0 : cmp < 0;
    }

    return QSortFilterProxyModel::lessThan(sourceLeft, sourceRight);
}
