/**
 * @file RepositoryTab.hpp
 * @brief Header for view packages using RepositoryTab.
 */

#ifndef REPOSITORYTAB_HPP
#define REPOSITORYTAB_HPP

#include <QAction>
#include <QFutureWatcher> //NOLINT
#include <QHash>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStringListModel>
#include <QVBoxLayout>
#include <QWidget>

#include <CategoryFilterProxyModel.hpp>
#include <PackageDetailsController.hpp>
#include <PackageTableModel.hpp>
#include <Packages.hpp>
#include <RulesManager.hpp>
#include <TableView.hpp>
#include <TextEdit.hpp>
#include <TreeWidget.hpp>
#include <VersionComboBoxDelegate.hpp>

/**
 * @enum ActionType
 * @brief Identifies package actions requested by shortcuts, context menus, or operations.
 */
enum class ActionType {
    Install,
    Update,
    Reinstall,
    Rollback,
    Remove,
    Build,
    UpdateBuild,
    Rebuild,
    Unselect,
    Lock,
    Unlock,
    Prioritize,
    Deprioritize
};

/**
 * @struct PendingPkg
 * @brief Represents a package or SlackBuild queued for installation, compilation, or removal.
 */
struct PendingPkg {
    QString name{};
    QString version{};
    QString repoName{};
    QString category{};
    QString fullDownloadUrl{};
    QString ascUrl{};
    QString md5sum{};
    QString ascMd5sum{};
    QString dependencyOf{};
    QString previousVersion{};
    QString rulePattern{};
    QString sbBaseUrl{};
    QString sbLocation{};
    QString sbFiles{};
    QString sbTag{};
    bool isSlackBuild{false};
};

/**
 * @struct PreparedTabResult
 * @brief Holds tab table rows, lookup index, and category list prepared asynchronously off the GUI thread.
 */
struct PreparedTabResult {
    quint64 generation{0};
    QList<PackageRowData> rows{};
    QMultiHash<QString, int> nameRowIndex{};
    QStringList sortedCategories{};
};

/**
 * @class RepositoryTab
 * @brief Manages the display of package repositories, providing a categorized view and package inspection interface.
 */
class RepositoryTab : public QWidget {
    Q_OBJECT

public:
    explicit RepositoryTab(QWidget *parent, bool isvisible, Packages *packagesManager, bool isSlackBuildTab = false);

    ~RepositoryTab() override;

    static QList<PackageRowData> buildTableRows(const QList<const PkgInfo *> &pkgs, const QString &repoContext,
                                                const QHash<PkgKey, RuleSt> &ruleStatuses,
                                                const QHash<QString, QList<const PkgInfo *> > *globalByName = nullptr,
                                                const QSet<QString> *installedNames = nullptr,
                                                QStringList *outSortedCategories = nullptr);

    static QList<PackageRowData> buildSlackBuildTableRows(const QList<SlackBuildInfo> &slackBuilds,
                                                          const QHash<PkgKey, RuleSt> &ruleStatuses = {},
                                                          QStringList *outSortedCategories = nullptr);

    void fillTableAsync(QList<PackageRowData> rows, const QStringList &sortedCategories);

    void setMirrorMap(const QMap<QString, QString> &mMap) { mirrorMap = mMap; }

    void setRuleStatuses(const QHash<PkgKey, RuleSt> &statuses) { ruleStatuses = statuses; }

    void updatePackageStatusBatch(const QList<PendingPkg> &pkgs, PkgStatus st) const;

    void refreshTable() const;

    void setGlobalPackages(const QHash<QString, QList<const PkgInfo *> > *all) { globalByName = all; }

    [[nodiscard]] bool isSlackBuildTab() const { return isSlackBuild; }

    [[nodiscard]] QList<PendingPkg> collectAvailableUpdates() const;

    [[nodiscard]] QList<PendingPkg> collectNewInstalls() const;

    void setSearchFilter(const QString &term) const { proxyModel->setSearchFilter(term); }

    void setStatusFilter(const StatusFilter filter) const { proxyModel->setStatusFilter(filter); }

signals:
    void packageActionRequested(const QList<PendingPkg> &pkgs, ActionType type);

    void packageUnselectRequested(const QList<PendingPkg> &pkgs);

    void batchLoadingFinished();

    void unselectAllRequested();

    void refreshRequested();

private:
    [[nodiscard]] static RuleEntry findMenuLockRule(const QString &pkg, const QString &repo,
                                                    const QList<RuleEntry> &rules);

    [[nodiscard]] RuleEntry findMenuPriorityRule(const PackageRowData &rowData, const QString &fallbackRepo,
                                                 const QList<RuleEntry> &rules) const;

    [[nodiscard]] bool canRollbackRow(const PackageRowData &rowData) const;

    [[nodiscard]] PendingPkg resolveRollback(const QString &pkg, const QList<const PkgInfo *> &list) const;

    void setupActions();

    void onAsyncDataReady();

    void executeCommand(ActionType cmd);

    void executeSlackBuildCommand(ActionType cmd);

    void onInstallShortcut() { executeCommand(ActionType::Install); }

    void onUpgradeShortcut() { executeCommand(ActionType::Update); }

    void onReinstallShortcut() { executeCommand(ActionType::Reinstall); }

    void onRollbackShortcut() { executeCommand(ActionType::Rollback); }

    void onRemoveShortcut() { executeCommand(ActionType::Remove); }

    void onBuildShortcut() { executeCommand(ActionType::Build); }

    void onUpdateBuildShortcut() { executeCommand(ActionType::UpdateBuild); }

    void onRebuildShortcut() { executeCommand(ActionType::Rebuild); }

    void onLockShortcut() { executeCommand(ActionType::Lock); }

    void onPrioritizeShortcut() { executeCommand(ActionType::Prioritize); }

    void onUnselectShortcut() { executeCommand(ActionType::Unselect); }

    void onVersionChanged(const QModelIndex &pIndex, int vIndex) const;

    void showContextMenu(const QPoint &pos);

    void onCategoryClicked(const QModelIndex &index) const;

    void onSelectionChanged(const QItemSelection &selected, const QItemSelection &deselected) const;

    [[nodiscard]] QList<const PkgInfo *> resolveCand(const QString &pkg, const QList<const PkgInfo *> &fallback) const;

    [[nodiscard]] PendingPkg createPendingPackage(const QString &pkg, const QString &ver, const QString &repo) const;

    [[nodiscard]] PendingPkg createPendingSlackBuild(const SlackBuildInfo &sb, const QString &repo) const;

    [[nodiscard]] PendingPkg resolveBestUpdate(const QString &pkg, const QList<const PkgInfo *> &list) const;

    [[nodiscard]] PkgInfo findDependencyCandidate(const QString &depName, const QString &parentRepoName) const;

    [[nodiscard]] SlackBuildInfo findSlackBuildDependencyCandidate(const QString &depName,
                                                                   const QString &parentRepoName) const;

    void addInstallWithDependencies(const QString &pkgName, const QString &version, const QString &repoName,
                                    QSet<QString> &addedToInstall, QList<PendingPkg> &installBatch,
                                    const QString &parentName = {}) const;

    void addBuildWithDependencies(const QString &sbName, const QString &version, const QString &repoName,
                                  QSet<QString> &addedToBuild, QSet<QString> &visiting,
                                  QList<PendingPkg> &buildBatch, const QString &parentName = {}) const;

    QAction *installAction{}, *upgradeAction{}, *reinstallAction{}, *rollbackAction{};
    QAction *removeAction{}, *lockAction{}, *priorityAct{}, *unselectAct{}, *unselectAllAct{};
    QAction *buildAction{}, *updateBuildAction{}, *rebuildAction{}, *refreshListAction{};
    QComboBox *readmeCombo{};
    QSplitter *splitter{};
    QTabWidget *detailsTab{};
    QStandardItemModel *catModel{};
    QStringListModel *fileModel{};
    QVBoxLayout *layout{};
    QFutureWatcher<PreparedTabResult> *loadWatcher{};

    CategoryFilterProxyModel *proxyModel{};
    PackageDetailsController *detailsController{};
    Packages *packagesManager{};
    PackageTableModel *packageModel{};
    TableView *packageTable{};
    TextEdit *infoText{}, *readmeText{};
    TreeWidget *catList{}, *fileList{};
    VersionComboBoxDelegate *versionDelegate{};

    QHash<PkgKey, RuleSt> ruleStatuses{};
    const QHash<QString, QList<const PkgInfo *> > *globalByName{nullptr};
    QMap<QString, QString> mirrorMap{};
    QMultiHash<QString, int> nameRowIndex{};
    quint64 loadGeneration{0};
    bool columnsNeedResize{true}, showCategories{false}, isSlackBuild{false};
};

#endif
