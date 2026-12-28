/**
 * @file Klass.hpp
 * @brief Header for main interface.
 */

#ifndef KLASS_HPP
#define KLASS_HPP

#include <atomic>
#include <memory>

#include <QHash>
#include <QPointer>
#include <QTabWidget>

#include <Buttons.hpp>
#include <HelperController.hpp>
#include <KlassUtils.hpp>
#include <MirrorManager.hpp>
#include <Mirrors.hpp>
#include <NewConfigDialog.hpp>
#include <NewConfigManager.hpp>
#include <Packages.hpp>
#include <RepoVerificationManager.hpp>
#include <RepositoryTab.hpp>
#include <RulesManagerDialog.hpp>
#include <SettingsDialog.hpp>
#include <SettingsManager.hpp>
#include <StatusBar.hpp>
#include <Terminal.hpp>

/**
 * @class Klass
 * @brief Main application window managing the layout and interface components.
 */
class Klass final : public QWidget {
    Q_OBJECT

public:
    explicit Klass(QWidget *parent = nullptr);

    ~Klass() override;

    void onUpdateAvailable();

    void setCheckingStatus(bool checking);

    bool requestSafeQuit();

signals:
    void databaseUpdateFinished();

protected:
    void closeEvent(QCloseEvent *event) override;

    void changeEvent(QEvent *event) override;

private:
    /**
     * @struct TabLoadOptions
     * @brief Carries snapshot configuration, generation token, and cancellation state for an async repository load.
     */
    struct TabLoadOptions {
        quint64 generation{0};
        bool reloadPackages{false};
        bool attachPatches{false};
        bool attachTesting{false};
        bool includeSlackBuildsInAll{false};
        std::shared_ptr<std::atomic<bool> > cancelFlag{};
        QPointer<RepositoryTab> allTab{};
    };

    void applySearchFilterToAllTabs() const;

    void applyStatusFilterToAllTabs() const;

    void handlePackageAction(const QList<PendingPkg> &pkgs, ActionType type);

    void handlePackageUnselectBatch(const QList<PendingPkg> &pkgs);

    void handleUnselectAll();

    void notifyAllTabsBatch(const QList<PendingPkg> &pkgs, PkgStatus status) const;

    void reloadRules() const;

    void loadRepositoryTabs(bool reloadPackages = false);

    void clearLoadedState();

    RepositoryTab *createAllPackagesTab(const QString &initialSearch, StatusFilter initialFilter);

    void runAsyncLoad(const TabLoadOptions &opts);

    void commitInitialLoad(quint64 gen,
                           std::shared_ptr<const QList<PkgInfo>> orphans,
                           QList<const PkgInfo *> localAllPackages,
                           QList<const SlackBuildInfo *> localAllSlackBuilds,
                           QHash<QString, QList<const PkgInfo *> > localGlobalByName,
                           QStringList allRepoNames,
                           const QPointer<RepositoryTab> &allTabPtr,
                           const QMap<QString, QString> &mirrorMap,
                           const QHash<PkgKey, RuleSt>& ruleStatuses,
                           QList<PackageRowData> allRows);

    void commitChecksumCache(quint64 gen, QHash<QString, QHash<QString, ChecksumEntry> > checksums) const;

    void markWorkerFinished(quint64 gen);

    void stopAsyncLoad();

    void enqueuePreparedTab(quint64 gen, QueuedTabData tabData);

    void startNextQueuedTab();

    void onTabBatchFinished(quint64 gen);

    void onAsyncLoadFinished();

    void connectTabSignals(const RepositoryTab *tab);

    void onUpdateFinished();

    void onUpdateFailed(const QString &reason);

    void onUpdateCancelled();

    void onSelectUpdates();

    void onTransactionFinished();

    void onTerminalRetryRequested() const;

    void handleVerificationAlert(const QString &alertType, const QString &repo, const QString &detail);

    void onApplyTransaction();

    void onSearchTextChanged(const QString &text) const;

    void onOpenSettings();

    void onOpenMirrorManager();

    void onOpenRulesManager();

    void onOpenNewConfigManager();

    void scanNewConfigFiles();

    void handleResolveNewConfig(const QList<NewConfigFileItem> &items);

    void onShowAbout();

    void onShowChangelog();

    void handleMirrorChangeRequested(const QString &url);

    void handleReposEnable(const QList<Mirrors::MirrorPlusEntry> &entries);

    void handleReposRemoved(const QStringList &names);

    void handleSlackBuildMirrorChangeRequested(const QString &url);

    void handleSlackBuildReposEnable(const QList<Mirrors::SlackBuildRepoEntry> &entries);

    void handleSlackBuildReposRemoved(const QStringList &names);

    void handleOfficialBranchesChanged(const Mirrors::OfficialBranches &branches);

    void handleRepoVerificationChanged(const RepoVerificationEntry &entry);

    void onMirrorManagerClosed();

    void handleAddRuleRequested(const RuleEntry &addRule);

    void handleDeleteRulesRequested(const QList<RuleEntry> &rules);

    void handleEditRuleRequested(const RuleEntry &oldRule, const RuleEntry &newRule);

    void handleAdminConfigSaveRequested(const QString &payload);

    void onUpdate();

    void onHelperReady();

    void onHelperFailed();

    void onMirrorUpdated();

    void onReposEnabled();

    void onReposDisabled();

    void onSlackBuildMirrorUpdated();

    void onSlackBuildReposEnabled();

    void onSlackBuildReposDisabled();

    void onOfficialBranchesUpdated();

    void onAdminConfigSaved() const;

    void updateStatusIndicator() const;

    bool checkDatabaseUpdateStatus();

    QComboBox *statusFilterCombo{};
    QHBoxLayout *searchLayout{}, *toolBarLayout{};
    QLabel *viewLabel{};
    QLineEdit *searchBar{};
    QTabWidget *tabWidget{};
    QVBoxLayout *mainLayout{}, *tabLayout{};
    QWidget *toolBarWidget{};
    QTimer *searchDebounceTimer{};

    Buttons *btnAdd{}, *btnException{}, *btnUpdate{}, *btnUp{}, *btnApply{}, *btnNewConfig{};
    Buttons *btnSettings{}, *btnChangelog{}, *btnAbout{};
    HelperController *helper{};
    Packages *packagesManager{};
    SettingsManager *settingsManager{};
    StatusBar *statusBar{};
    Terminal *terminalDialog{};

    QPointer<MirrorManager> mirrorManager{nullptr};
    QPointer<RulesManagerDialog> rulesManagerDialog{nullptr};
    QPointer<NewConfigDialog> newConfigDialog{nullptr};
    QPointer<SettingsDialog> settingsDialog{nullptr};
    RuleEntry rule{}, edit{};

    std::shared_ptr<const QList<PkgInfo>> orphanStorage{};
    QHash<QString, QList<const PkgInfo *> > globalByName;
    QList<PendingPkg> pendingInstalls{}, pendingReinstalls{}, pendingRollbacks{}, pendingRemoves{}, pendingUpdates{};
    QList<PendingPkg> pendingBuilds{}, pendingUpdateBuilds{}, pendingRebuilds{};
    QList<const PkgInfo *> allPackages{};
    QList<const SlackBuildInfo *> allSlackBuilds{};
    QList<QueuedTabData> queuedTabs{};
    QList<Mirrors::MirrorPlusEntry> pendingRepoEnable{};
    QList<Mirrors::SlackBuildRepoEntry> pendingSlackBuildEnable{};
    QList<NewConfigFileItem> pendingNewConfigFiles{};
    QList<RuleEntry> pendingRules{}, pendingRulesToRemove{};
    QStringList pendingRepoDisable{}, pendingSlackBuildDisable{}, cachedRepos{};
    QString pendingMirrorUrl{}, pendingSlackBuildUrl{}, pendingAdminConfigPayload{}, pendingNewConfigPayload{};
    Mirrors::OfficialBranches pendingOfficialBranches{};
    RepoVerificationEntry pendingRepoVerification{};
    PendingAction lastTerminalAction{PendingAction::None};

    QThread *loadThread{nullptr};
    std::shared_ptr<std::atomic<bool> > loadCancelFlag{};
    quint64 loadGeneration{0};
    bool batchInProgress{false}, workerLoadFinished{false};
    bool updateNotificationShown{false}, hasPendingMirrorUpdate{false}, isCheckingUpdates{false};
    bool isUpdatingDatabase{false}, lastUpdateFailed{false}, hasPendingSlackBuildUrl{false};
};

#endif
