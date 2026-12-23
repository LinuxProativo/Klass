/**
 * @file PackageDetailsController.hpp
 * @brief Controller responsible for populating package/SlackBuild Info and Files panels.
 */

#ifndef PACKAGEDETAILSCONTROLLER_HPP
#define PACKAGEDETAILSCONTROLLER_HPP

#include <QObject>
#include <QStringListModel>
#include <QTabWidget>

#include <PackageTableModel.hpp>
#include <Packages.hpp>
#include <TextEdit.hpp>

/**
 * @class PackageDetailsController
 * @brief Updates the Info text view and Files tree model owned by RepositoryTab.
 */
class PackageDetailsController final : public QObject {
    Q_OBJECT

public:
    explicit PackageDetailsController(Packages *packagesManager, QTabWidget *detailsTab, TextEdit *infoText,
                                      QStringListModel *fileModel, QObject *parent = nullptr);

    void showDetails(const PackageRowData &rowData, const QString &fallbackRepoName,
                     const QMap<QString, QString> &mirrorMap, bool isSlackBuild);

    void updateFileList();

private:
    void renderBinaryInfo(const PackageRowData &rowData, const QString &repoName,
                          const QMap<QString, QString> &mirrorMap);

    void renderSlackBuildInfo(const PackageRowData &rowData, const QString &repoName,
                              const QMap<QString, QString> &mirrorMap);

    void setupTextFormats(const QStringList &labels);

    void appendField(QTextCursor cursor, const QString &label, const QString &value) const;

    void appendDependencyField(QTextCursor cursor, const QString &label, const QString &value) const;

    Packages *packagesManager{};
    QTabWidget *detailsTab{};
    TextEdit *infoText{};
    QStringListModel *fileModel{};

    QString activeFileSignature{}, selectedPkgName{}, selectedPkgVersion{};
    QTextBlockFormat depMidFormat{}, depLastFormat{}, descFormat{}, fieldFormat{};
    QTextCharFormat boldFormat{}, normalFormat{};
    bool selectedPkgInstalled{false};
};

#endif