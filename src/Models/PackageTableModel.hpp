/**
 * @file PackageTableModel.hpp
 * @brief Header for custom lightweight table model for package management.
 */

#ifndef PACKAGETABLEMODEL_HPP
#define PACKAGETABLEMODEL_HPP

#include <QAbstractTableModel>
#include <QList>
#include <QMetaType>

#include <Packages.hpp>
#include <SlackwareUtils.hpp>
#include <StatusIcons.hpp>

/**
 * @struct PackageRowData
 * @brief Memory-efficient contiguous representation of a package table row.
 */
struct PackageRowData {
    QString name{};
    QString version{};
    QString description{};
    QString category{};
    QString repoName{};
    QString targetVersion{};
    QString targetRepo{};
    QList<const PkgInfo *> pkgList{};
    PkgStatus status{PkgStatus::Available};
    PkgStatus pendingStatus{PkgStatus::Reset};
    bool isPrioritized{false};
    bool hasUpdate{false};
    bool isInstalled{false};
    bool isSlackBuild{false};
};

Q_DECLARE_METATYPE(QList<const PkgInfo*>)

/**
 * @class PackageTableModel
 * @brief Custom table model replacing QStandardItemModel for drastic RAM reduction.
 */
class PackageTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    explicit PackageTableModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;

    [[nodiscard]] int columnCount(const QModelIndex &parent = QModelIndex()) const override;

    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    void setRows(QList<PackageRowData> rows);

    void reserveRows(int count);

    void appendRows(QList<PackageRowData> rows);

    [[nodiscard]] PackageRowData &rowAt(const int row) { return m_rows[row]; }

    [[nodiscard]] const PackageRowData &rowAt(const int row) const { return m_rows.at(row); }

    void notifyRowChanged(int row);

    void notifyStatusChanged(int row);

    void clear();

private:
    QList<PackageRowData> m_rows{};
};

#endif
