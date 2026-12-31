/**
 * @file Klass.cpp
 * @brief This file serves as the main application interface, managing the window layout and components.
 */

#include <QMessageBox>
#include <QPushButton>
#include <QTimer>

#include <About.hpp>
#include <AdminConfigManager.hpp>
#include <ChangeLog.hpp>
#include <Debug.hpp>
#include <HelperProtocol.hpp>
#include <Klass.hpp>
#include <Packages.hpp>
#include <SettingsDialog.hpp>
#include <SlackwareUtils.hpp>
#include <SummaryDialog.hpp>
#include <Utils.hpp>

/**
 * @brief Constructs the main application window and initializes its components.
 * @param parent Pointer to the parent widget.
 */
Klass::Klass(QWidget *parent) : QWidget(parent) {
    this->setWindowTitle(tr("Klass Package Manager"));
    this->setWindowIcon(QIcon(DefaultPath::defaultPath("klass.svg")));
    this->setAttribute(Qt::WA_StaticContents);

    terminalDialog = new Terminal(this);
    helper = new HelperController(terminalDialog, this);
    connect(terminalDialog, &Terminal::retryRequested, this, &Klass::onTerminalRetryRequested);
    connect(helper, &HelperController::helperReady, this, &Klass::onHelperReady);
    connect(helper, &HelperController::helperFailed, this, &Klass::onHelperFailed);
    connect(helper, &HelperController::updateFinished, this, &Klass::onUpdateFinished);
    connect(helper, &HelperController::updateFailed, this, &Klass::onUpdateFailed);
    connect(helper, &HelperController::updateCancelled, this, &Klass::onUpdateCancelled);
    connect(helper, &HelperController::updateRules, this, &Klass::reloadRules);
    connect(helper, &HelperController::mirrorUpdated, this, &Klass::onMirrorUpdated);
    connect(helper, &HelperController::reposEnabled, this, &Klass::onReposEnabled);
    connect(helper, &HelperController::reposDisabled, this, &Klass::onReposDisabled);
    connect(helper, &HelperController::slackBuildMirrorUpdated, this, &Klass::onSlackBuildMirrorUpdated);
    connect(helper, &HelperController::slackBuildReposEnabled, this, &Klass::onSlackBuildReposEnabled);
    connect(helper, &HelperController::slackBuildReposDisabled, this, &Klass::onSlackBuildReposDisabled);
    connect(helper, &HelperController::officialBranchesUpdated, this, &Klass::onOfficialBranchesUpdated);
    connect(helper, &HelperController::adminConfigSaved, this, &Klass::onAdminConfigSaved);
    connect(helper, &HelperController::transactionFinished, this, &Klass::onTransactionFinished);
    connect(helper, &HelperController::verificationAlert, this, &Klass::handleVerificationAlert);
    connect(helper, &HelperController::newConfigFinished, this, &Klass::scanNewConfigFiles);

    packagesManager = new Packages(this, false);
    settingsManager = new SettingsManager(this);
    hasPendingMirrorUpdate = settingsManager->pendingDatabaseUpdate();

    searchBar = new QLineEdit(this);
    searchBar->setMinimumHeight(30);
    searchBar->setPlaceholderText(" " + tr("Search packages") + "...");
    connect(searchBar, &QLineEdit::textChanged, this, &Klass::onSearchTextChanged);

    auto *resetButton = new Buttons(Icon::Id::Reset, tr("Clear Search"), 26);
    connect(resetButton, &Buttons::clicked, searchBar, &QLineEdit::clear);

    searchDebounceTimer = new QTimer(this);
    searchDebounceTimer->setSingleShot(true);
    searchDebounceTimer->setInterval(250);
    connect(searchDebounceTimer, &QTimer::timeout, this, &Klass::applySearchFilterToAllTabs);

    btnAdd = new Buttons(Icon::Id::Add, tr("Add/Manage Slackware Mirrors"));
    connect(btnAdd, &Buttons::clicked, this, &Klass::onOpenMirrorManager);

    btnException = new Buttons(Icon::Id::Exception, tr("Manage Priorities/Exception Rules"));
    connect(btnException, &Buttons::clicked, this, &Klass::onOpenRulesManager);

    btnUpdate = new Buttons(Icon::Id::Update, tr("Update Database"));
    connect(btnUpdate, &Buttons::clicked, this, &Klass::onUpdate);

    btnUp = new Buttons(Icon::Id::Up, tr("Select Updates"));
    connect(btnUp, &Buttons::clicked, this, &Klass::onSelectUpdates);

    btnApply = new Buttons(Icon::Id::Apply, tr("Apply Updates"));
    connect(btnApply, &Buttons::clicked, this, &Klass::onApplyTransaction);

    btnNewConfig = new Buttons(Icon::Id::New, tr("Manage .new Configuration Files"));
    connect(btnNewConfig, &Buttons::clicked, this, &Klass::onOpenNewConfigManager);

    btnSettings = new Buttons(Icon::Id::Settings, tr("Settings"));
    connect(btnSettings, &Buttons::clicked, this, &Klass::onOpenSettings);

    btnChangelog = new Buttons(Icon::Id::Changelog, tr("View Changelog"));
    connect(btnChangelog, &Buttons::clicked, this, &Klass::onShowChangelog);

    btnAbout = new Buttons(Icon::Id::About, tr("About"));
    connect(btnAbout, &Buttons::clicked, this, &Klass::onShowAbout);

    QFont font = this->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() + 1.0);

    viewLabel = new QLabel(tr("View") + QStringLiteral(":"), this);
    viewLabel->setFont(font);

    const Icon::IconManager iconFactory(16);
    statusFilterCombo = new QComboBox(this);
    statusFilterCombo->setMinimumHeight(30);
    statusFilterCombo->addItem(tr("All Packages"), static_cast<int>(StatusFilter::All));
    statusFilterCombo->addItem(StatusIcons::statusIcon(PkgStatus::Installed), tr("Installed"),
                               static_cast<int>(StatusFilter::Installed));
    statusFilterCombo->addItem(StatusIcons::statusIcon(PkgStatus::Available), tr("Not Installed"),
                               static_cast<int>(StatusFilter::NotInstalled));
    statusFilterCombo->addItem(iconFactory.getIcon(Icon::Id::MarkUpdate, COLOR_PURPLE), tr("Updatable"),
                               static_cast<int>(StatusFilter::Updatable));
    statusFilterCombo->addItem(StatusIcons::statusIcon(PkgStatus::Excluded), tr("Blocked"),
                               static_cast<int>(StatusFilter::Excluded));
    statusFilterCombo->addItem(iconFactory.getIcon(Icon::Id::MarkPriority, COLOR_PURPLE), tr("Prioritized"),
                               static_cast<int>(StatusFilter::Prioritized));
    statusFilterCombo->addItem(iconFactory.getIcon(Icon::Id::MarkInstall, COLOR_GREEN), tr("Pending"),
                               static_cast<int>(StatusFilter::Pending));

    connect(statusFilterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &Klass::applyStatusFilterToAllTabs);

    searchLayout = new QHBoxLayout(searchBar);
    searchLayout->addWidget(resetButton, 0, Qt::AlignRight | Qt::AlignVCenter);
    searchLayout->setContentsMargins(0, 0, 2, 0);
    searchBar->setLayout(searchLayout);

    toolBarWidget = new QWidget(this);
    toolBarLayout = new QHBoxLayout(toolBarWidget);
    toolBarLayout->setContentsMargins(10, 0, 10, 0);
    toolBarLayout->setSpacing(0);
    toolBarLayout->addWidget(btnAdd);
    toolBarLayout->addWidget(btnException);
    toolBarLayout->addSpacing(15);
    toolBarLayout->addWidget(btnUpdate);
    toolBarLayout->addWidget(btnUp);
    toolBarLayout->addWidget(btnApply);
    toolBarLayout->addWidget(btnNewConfig);
    toolBarLayout->addSpacing(20);
    toolBarLayout->addWidget(viewLabel);
    toolBarLayout->addSpacing(5);
    toolBarLayout->addWidget(statusFilterCombo);
    toolBarLayout->addSpacing(5);
    toolBarLayout->addWidget(searchBar);
    toolBarLayout->addSpacing(15);
    toolBarLayout->addWidget(btnSettings);
    toolBarLayout->addWidget(btnChangelog);
    toolBarLayout->addWidget(btnAbout);

    tabWidget = new QTabWidget(this);
    tabLayout = new QVBoxLayout();
    tabLayout->setContentsMargins(10, 0, 10, 0);
    tabLayout->addWidget(tabWidget);

    statusBar = new StatusBar(this);

    mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 10, 0, 0);
    mainLayout->addWidget(toolBarWidget);
    mainLayout->addSpacing(5);
    mainLayout->addLayout(tabLayout);
    mainLayout->addSpacing(5);
    mainLayout->addWidget(statusBar);

    loadRepositoryTabs(true);
}

/**
 * @brief Destructor ensuring any running asynchronous loading thread is stopped safely.
 */
Klass::~Klass() {
    if (helper)
        helper->blockSignals(true);
    if (mirrorManager)
        mirrorManager->blockSignals(true);
    if (rulesManagerDialog)
        rulesManagerDialog->blockSignals(true);
    if (newConfigDialog)
        newConfigDialog->blockSignals(true);
    if (settingsDialog)
        settingsDialog->blockSignals(true);

    stopAsyncLoad();
}

/**
 * @brief Cancels and waits for any active asynchronous repository loading thread.
 */
void Klass::stopAsyncLoad() {
    ++loadGeneration;
    if (loadCancelFlag)
        loadCancelFlag->store(true, std::memory_order_relaxed);
    if (loadThread) {
        loadThread->wait();
        delete loadThread;
        loadThread = nullptr;
    }
    queuedTabs.clear();
    batchInProgress = false;
    workerLoadFinished = false;
}

/**
 * @brief Propagates the search bar text to all active repository tabs.
 */
void Klass::applySearchFilterToAllTabs() const {
    const QString filterText = searchBar->text().trimmed();

    for (int i = 0; i < tabWidget->count(); ++i) {
        if (const auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i)))
            tab->setSearchFilter(filterText);
    }
}

/**
 * @brief Propagates the selected status filter from the toolbar combo box to all active repository tabs.
 */
void Klass::applyStatusFilterToAllTabs() const {
    const auto filter = static_cast<StatusFilter>(statusFilterCombo->currentData().toInt());

    for (int i = 0; i < tabWidget->count(); ++i) {
        if (const auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i)))
            tab->setStatusFilter(filter);
    }
}

/**
 * @brief Connects signal-slot relationships for a newly created repository tab.
 * @param tab Pointer to the RepositoryTab instance to configure.
 */
void Klass::connectTabSignals(const RepositoryTab *tab) {
    connect(tab, &RepositoryTab::packageActionRequested, this, &Klass::handlePackageAction);
    connect(tab, &RepositoryTab::packageUnselectRequested, this, &Klass::handlePackageUnselectBatch);
    connect(tab, &RepositoryTab::unselectAllRequested, this, &Klass::handleUnselectAll);
    connect(tab, &RepositoryTab::refreshRequested, this, [this] { loadRepositoryTabs(true); }, Qt::QueuedConnection);
}

/**
 * @brief Checks if a database update is required or available and warns the user if so.
 * @return True if marking updates must be blocked until the database is updated; false otherwise.
 */
bool Klass::checkDatabaseUpdateStatus() {
    if (hasPendingMirrorUpdate) {
        QMessageBox::warning(
            this,
            tr("Database Update Required"),
            tr("Repositories have changed. Please update the database before marking updates.")
        );
        return true;
    }

    if (updateNotificationShown) {
        QMessageBox::warning(
            this,
            tr("Database Update Available"),
            tr("A database update is available. Please update the database before marking updates.")
        );
        return true;
    }

    return false;
}

/**
 * @brief Handles incoming package action requests from repository tabs.
 * @param pkgs The PendingPackage struct containing packages metadata.
 * @param type The action type requested.
 */
void Klass::handlePackageAction(const QList<PendingPkg> &pkgs, const ActionType type) {
    if (pkgs.isEmpty() || type == ActionType::Update && checkDatabaseUpdateStatus())
        return;

    if (type == ActionType::Unlock || type == ActionType::Deprioritize) {
        const QString ruleType = type == ActionType::Unlock ? EXCEPT : PRIORITY;
        pendingRules.clear();
        pendingRules.reserve(pkgs.size());
        for (const auto &pkg: pkgs)
            pendingRules.append({ruleType, pkg.repoName, BY_PKG, pkg.rulePattern});

        helper->setupHelper(PendingAction::DeleteRule);
        return;
    }

    if (type == ActionType::Lock || type == ActionType::Prioritize) {
        const QString ruleType = type == ActionType::Lock ? EXCEPT : PRIORITY;
        const QList<RuleEntry> currentRules = RulesManager::loadRules();

        pendingRules.clear();
        pendingRules.reserve(pkgs.size());
        pendingRulesToRemove.clear();

        for (const auto &pkg: pkgs) {
            pendingRules.append({ruleType, pkg.repoName, BY_PKG, pkg.rulePattern});

            for (const RuleEntry &r: currentRules) {
                if (r.scope != BY_PKG || !RuleEntry::matchesPackageExact(r.rule, pkg.name))
                    continue;

                if (type == ActionType::Prioritize) {
                    const bool isMenuBlock = r.type == EXCEPT && (r.repo == OFFICIAL_REPOSITORIES ||
                                                                  r.repo == ALL_REPOSITORIES || r.repo == pkg.repoName);
                    const bool isOtherPriority = r.type == PRIORITY && r.repo != pkg.repoName;
                    if (isMenuBlock || isOtherPriority)
                        pendingRulesToRemove.append(r);
                } else {
                    const bool sameRepoOrOfficial = r.repo == pkg.repoName ||
                                                    (pkg.repoName == OFFICIAL_REPOSITORIES &&
                                                     SlackUtils::isOfficialRepo(r.repo));
                    if (r.type == PRIORITY && sameRepoOrOfficial)
                        pendingRulesToRemove.append(r);
                }
            }
        }

        helper->setupHelper(PendingAction::ApplyRules);
        return;
    }

    if (type == ActionType::Build) {
        QSet<QPair<QString, QString> > alreadyInBuilds;
        alreadyInBuilds.reserve(pendingBuilds.size());
        for (const auto &b: std::as_const(pendingBuilds))
            alreadyInBuilds.insert({b.name, b.repoName});

        QList<PendingPkg> newBuilds;
        newBuilds.reserve(pkgs.size());
        for (const auto &pkg: pkgs) {
            if (!alreadyInBuilds.contains({pkg.name, pkg.repoName})) {
                alreadyInBuilds.insert({pkg.name, pkg.repoName});
                newBuilds.append(pkg);
            }
        }

        if (!newBuilds.isEmpty()) {
            handlePackageUnselectBatch(newBuilds);
            pendingBuilds.append(newBuilds);
            notifyAllTabsBatch(newBuilds, PkgStatus::PendingInstall);
        }
        return;
    }

    handlePackageUnselectBatch(pkgs);

    PkgStatus status;
    if (type == ActionType::Install) {
        pendingInstalls.append(pkgs);
        status = PkgStatus::PendingInstall;
    } else if (type == ActionType::Update) {
        pendingUpdates.append(pkgs);
        status = PkgStatus::PendingUpdate;
    } else if (type == ActionType::Reinstall) {
        pendingReinstalls.append(pkgs);
        status = PkgStatus::PendingReinstall;
    } else if (type == ActionType::Rollback) {
        pendingRollbacks.append(pkgs);
        status = PkgStatus::PendingRollback;
    } else if (type == ActionType::Remove) {
        pendingRemoves.append(pkgs);
        status = PkgStatus::PendingRemove;
    } else if (type == ActionType::UpdateBuild) {
        pendingUpdateBuilds.append(pkgs);
        status = PkgStatus::PendingUpdate;
    } else if (type == ActionType::Rebuild) {
        pendingRebuilds.append(pkgs);
        status = PkgStatus::PendingReinstall;
    } else return;

    notifyAllTabsBatch(pkgs, status);
}

/**
 * @brief Resolves and queues every available update across all open tabs with optional confirmation and filters.
 */
void Klass::onSelectUpdates() {
    if (checkDatabaseUpdateStatus())
        return;

    if (settingsManager->confirmSelectAllUpdates()) {
        const auto res = QMessageBox::question(
            this,
            tr("Select All Updates"),
            tr("Are you sure you want to select all available package updates?"),
            QMessageBox::Yes | QMessageBox::No
        );
        if (res != QMessageBox::Yes)
            return;
    }

    const bool officialOnly = settingsManager->officialUpdatesOnly();

    QList<PendingPkg> allUpdates{}, allNewInstalls{};
    QSet<QString> seenUpdates{}, seenInstalls{};

    for (int i = 0; i < tabWidget->count(); ++i) {
        if (const auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i))) {
            if (tab->isSlackBuildTab())
                continue;

            const QString repoName = tab->property("repoName").toString();
            if (officialOnly && repoName != ALL_REPOSITORIES && !SlackUtils::isOfficialRepo(repoName))
                continue;

            for (const auto &update: tab->collectAvailableUpdates()) {
                if (officialOnly && !SlackUtils::isOfficialRepo(update.repoName))
                    continue;

                if (!seenUpdates.contains(update.name)) {
                    seenUpdates.insert(update.name);
                    allUpdates.append(update);
                }
            }
            for (const auto &install: tab->collectNewInstalls()) {
                if (officialOnly && !SlackUtils::isOfficialRepo(install.repoName))
                    continue;

                if (!seenInstalls.contains(install.name)) {
                    seenInstalls.insert(install.name);
                    allNewInstalls.append(install);
                }
            }
        }
    }

    handlePackageAction(allUpdates, ActionType::Update);
    if (!allNewInstalls.isEmpty())
        handlePackageAction(allNewInstalls, ActionType::Install);
}

/**
 * @brief Populates the transaction summary from the current pending queues, preserving temporary SlackBuild env vars.
 */
void Klass::onApplyTransaction() {
    const QString initialGlobalEnv = hasPendingSlackBuildGlobalEnv
                                         ? pendingSlackBuildGlobalEnv
                                         : AdminConfigManager().slackBuildGlobalEnv();

    SummaryDialog summaryDialog(this);
    summaryDialog.loadTransaction(pendingInstalls, pendingUpdates, pendingReinstalls, pendingRollbacks,
                                  pendingRemoves, pendingBuilds, pendingUpdateBuilds, pendingRebuilds,
                                  initialGlobalEnv);

    const int execResult = summaryDialog.exec();

    pendingBuilds = summaryDialog.builds();
    pendingUpdateBuilds = summaryDialog.updateBuilds();
    pendingRebuilds = summaryDialog.rebuilds();
    if (summaryDialog.hasGlobalSlackBuildEnvOverride()) {
        pendingSlackBuildGlobalEnv = summaryDialog.globalSlackBuildEnv();
        hasPendingSlackBuildGlobalEnv = true;
    }

    if (execResult == QDialog::Accepted)
        helper->setupHelper(PendingAction::ProcessTransaction);
}

/**
 * @brief Removes a package from all pending action queues and restores its default status icon.
 * @param pkgs The PendingPackage struct identifying the package to unselect.
 */
void Klass::handlePackageUnselectBatch(const QList<PendingPkg> &pkgs) {
    if (pkgs.isEmpty()) return;

    QSet<std::pair<QString, QString> > toRemoveBinary;
    QSet<std::pair<QString, QString> > toRemoveSlackBuild;
    for (const auto &pkg: pkgs) {
        if (pkg.isSlackBuild)
            toRemoveSlackBuild.insert({pkg.name, pkg.repoName});
        else
            toRemoveBinary.insert({pkg.name, pkg.version});
    }

    auto removeByDetails = [&](QList<PendingPkg> &list) {
        list.removeIf([&](const PendingPkg &p) {
            if (p.isSlackBuild)
                return toRemoveSlackBuild.contains({p.name, p.repoName});
            return toRemoveBinary.contains({p.name, p.version});
        });
    };

    removeByDetails(pendingInstalls);
    removeByDetails(pendingUpdates);
    removeByDetails(pendingReinstalls);
    removeByDetails(pendingRemoves);
    removeByDetails(pendingBuilds);
    removeByDetails(pendingUpdateBuilds);
    removeByDetails(pendingRebuilds);

    if (pendingBuilds.isEmpty() && pendingUpdateBuilds.isEmpty() && pendingRebuilds.isEmpty()) {
        pendingSlackBuildGlobalEnv.clear();
        hasPendingSlackBuildGlobalEnv = false;
    }

    notifyAllTabsBatch(pkgs, PkgStatus::Reset);
}

/**
 * @brief Clears all pending binary and SlackBuild queues and resets status icons across every tab.
 */
void Klass::handleUnselectAll() {
    QList<PendingPkg> allPending;
    allPending.reserve(pendingInstalls.size() + pendingUpdates.size() + pendingReinstalls.size() +
                       pendingRemoves.size() + pendingBuilds.size() + pendingUpdateBuilds.size() +
                       pendingRebuilds.size());
    allPending.append(pendingInstalls);
    allPending.append(pendingUpdates);
    allPending.append(pendingReinstalls);
    allPending.append(pendingRemoves);
    allPending.append(pendingBuilds);
    allPending.append(pendingUpdateBuilds);
    allPending.append(pendingRebuilds);

    if (allPending.isEmpty())
        return;

    pendingInstalls.clear();
    pendingUpdates.clear();
    pendingReinstalls.clear();
    pendingRemoves.clear();
    pendingBuilds.clear();
    pendingUpdateBuilds.clear();
    pendingRebuilds.clear();
    pendingSlackBuildGlobalEnv.clear();
    hasPendingSlackBuildGlobalEnv = false;

    notifyAllTabsBatch(allPending, PkgStatus::Reset);
}

/**
 * @brief Propagates a status icon change for a batch of packages to all active repository tabs.
 * @param pkgs The batch of packages to update.
 * @param status The icon symbol to set, or reset status to restore default status.
 */
void Klass::notifyAllTabsBatch(const QList<PendingPkg> &pkgs, const PkgStatus status) const {
    if (pkgs.isEmpty()) return;

    for (int i = 0; i < tabWidget->count(); ++i) {
        if (const auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i)))
            tab->updatePackageStatusBatch(pkgs, status);
    }
}

/**
 * @brief Reloads and updates exception and priority rules across active tabs without rebuilding package trees.
 */
void Klass::reloadRules() const {
    const QList<RuleEntry> updatedRules = RulesManager::loadRules();
    const QHash<PkgKey, RuleSt> statuses = RulesManager::resolveStatuses(allPackages, updatedRules, allSlackBuilds);

    if (rulesManagerDialog)
        rulesManagerDialog->loadRules(updatedRules);

    for (int i = 0; i < tabWidget->count(); ++i) {
        if (auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i))) {
            tab->setRuleStatuses(statuses);
            tab->refreshTable();
        }
    }

    updateStatusIndicator();
}

/**
 * @brief Evaluates available updates across tabs and updates the status bar indicator.
 */
void Klass::updateStatusIndicator() const {
    if (isUpdatingDatabase) {
        statusBar->setStatus(StatusState::Updating);
        return;
    }

    if (isCheckingUpdates) {
        statusBar->setStatus(StatusState::Checking);
        return;
    }

    if (lastUpdateFailed) {
        statusBar->setStatus(StatusState::UpdateError);
        return;
    }

    if (hasPendingMirrorUpdate) {
        statusBar->setStatus(StatusState::DatabaseUpdateRequired);
        return;
    }

    if (updateNotificationShown) {
        statusBar->setStatus(StatusState::DatabaseAvailable);
        return;
    }

    int updateCount = 0;
    QSet<QString> counted;

    for (int i = 0; i < tabWidget->count(); ++i) {
        if (const auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i))) {
            for (const auto &pkg: tab->collectAvailableUpdates()) {
                if (!counted.contains(pkg.name)) {
                    counted.insert(pkg.name);
                    ++updateCount;
                }
            }
        }
    }

    const int newConfigCount = static_cast<int>(pendingNewConfigFiles.size());

    if (updateCount > 0 && newConfigCount > 0)
        statusBar->setStatus(StatusState::PackagesAndNewConfigAvailable, updateCount, newConfigCount);
    else if (updateCount > 0)
        statusBar->setStatus(StatusState::PackagesAvailable, updateCount);
    else if (newConfigCount > 0)
        statusBar->setStatus(StatusState::NewConfigAvailable, 0, newConfigCount);
    else
        statusBar->setStatus(StatusState::UpToDate);
}

/**
 * @brief Scans the filesystem for Slackware .new configuration files and updates UI status.
 */
void Klass::scanNewConfigFiles() {
    pendingNewConfigFiles = NewConfigManager::scanNewFiles();
    updateStatusIndicator();

    if (newConfigDialog && newConfigDialog->isVisible())
        newConfigDialog->updateFileList(pendingNewConfigFiles);
}

/**
 * @brief Opens the Slackware .new configuration resolution dialog or notifies if none exist.
 */
void Klass::onOpenNewConfigManager() {
    scanNewConfigFiles();
    if (pendingNewConfigFiles.isEmpty()) {
        QMessageBox::information(this, tr("Configuration Files"),
                                 tr("No .new configuration files found on the system."));
        return;
    }

    newConfigDialog = new NewConfigDialog(pendingNewConfigFiles, helper, this);
    connect(newConfigDialog, &NewConfigDialog::applyResolutionRequested, this, &Klass::handleResolveNewConfig);
    newConfigDialog->show();
}

/**
 * @brief Serializes the resolution actions and dispatches them to the privileged helper.
 * @param items List of configuration files and their assigned resolution actions.
 */
void Klass::handleResolveNewConfig(const QList<NewConfigFileItem> &items) {
    QStringList parts;
    for (const auto &item: items) {
        if (item.action == NewConfigAction::Overwrite)
            parts << QStringLiteral("OVERWRITE|") + item.newFilePath;
        else if (item.action == NewConfigAction::Remove)
            parts << QStringLiteral("REMOVE|") + item.newFilePath;
    }

    if (parts.isEmpty())
        return;

    const bool backup = settingsManager ? settingsManager->backupOriginalOnOverwrite() : true;
    pendingNewConfigPayload = QStringLiteral("BACKUP=%1;").arg(backup ? 1 : 0) + parts.join(u';');
    helper->setupHelper(PendingAction::ResolveNewConfig);
}

/**
 * @brief Sets the status bar checking state.
 * @param checking True when update checking is in progress.
 */
void Klass::setCheckingStatus(const bool checking) {
    isCheckingUpdates = checking;
    updateStatusIndicator();
}

/**
 * @brief Ensures terminal routines are canceled or completed cleanly before accepting forced exits.
 * @return True if exit is allowed or all processes finished; False if user aborted the exit prompt.
 */
bool Klass::requestSafeQuit() {
    if (terminalDialog && terminalDialog->isVisible() && !terminalDialog->isFinished()) {
        this->show();
        terminalDialog->raise();
        terminalDialog->activateWindow();

        if (!terminalDialog->confirmIfNeeded())
            return false;
    }

    QCoreApplication::quit();
    return true;
}

/**
 * @brief Clears pending transaction queues and cached package structures before a reload.
 */
void Klass::clearLoadedState() {
    pendingInstalls.clear();
    pendingUpdates.clear();
    pendingReinstalls.clear();
    pendingRollbacks.clear();
    pendingRemoves.clear();
    pendingBuilds.clear();
    pendingUpdateBuilds.clear();
    pendingRebuilds.clear();
    pendingSlackBuildGlobalEnv.clear();
    hasPendingSlackBuildGlobalEnv = false;
    globalByName.clear();
    allPackages.clear();
    allSlackBuilds.clear();
    orphanStorage.reset();
}

/**
 * @brief Creates, configures, and adds the combined "All Packages" tab.
 * @param initialSearch Initial search query to apply.
 * @param initialFilter Initial status filter to apply.
 * @return Pointer to the newly created RepositoryTab.
 */
RepositoryTab *Klass::createAllPackagesTab(const QString &initialSearch, const StatusFilter initialFilter) {
    auto *allTab = new RepositoryTab(tabWidget, false, packagesManager);
    allTab->setProperty("repoName", ALL_REPOSITORIES);
    allTab->setGlobalPackages(&globalByName);
    connectTabSignals(allTab);

    if (!initialSearch.isEmpty())
        allTab->setSearchFilter(initialSearch);
    if (initialFilter != StatusFilter::All)
        allTab->setStatusFilter(initialFilter);

    tabWidget->addTab(allTab, tr("All Packages"));
    return allTab;
}

/**
 * @brief Commits the initial loaded universe and starts populating the "All Packages" tab.
 * @param gen Generation token used to discard obsolete loads.
 * @param orphans Shared ownership list of resolved orphan packages.
 * @param localAllPackages Flat list of binary package pointers.
 * @param localAllSlackBuilds Flat list of SlackBuild pointers.
 * @param localGlobalByName Global name-to-instances lookup map.
 * @param allRepoNames Ordered list of binary and SlackBuild repository names for RulesManagerDialog.
 * @param allTabPtr Guarded pointer to the "All Packages" tab.
 * @param mirrorMap Active binary mirror URL map.
 * @param ruleStatuses Pre-resolved rule statuses map.
 * @param allRows Pre-built and pre-sorted rows for the "All Packages" tab.
 */
void Klass::commitInitialLoad(const quint64 gen, std::shared_ptr<const QList<PkgInfo>> orphans,
                              QList<const PkgInfo *> localAllPackages,
                              QList<const SlackBuildInfo *> localAllSlackBuilds,
                              QHash<QString, QList<const PkgInfo *> > localGlobalByName,
                              QStringList allRepoNames, const QPointer<RepositoryTab> &allTabPtr,
                              const QMap<QString, QString> &mirrorMap, const QHash<PkgKey, RuleSt> &ruleStatuses,
                              QList<PackageRowData> allRows) {
    if (gen != loadGeneration)
        return;

    orphanStorage = std::move(orphans);
    allPackages = std::move(localAllPackages);
    allSlackBuilds = std::move(localAllSlackBuilds);
    globalByName = std::move(localGlobalByName);
    cachedRepos = std::move(allRepoNames);

    if (!allTabPtr)
        return;

    allTabPtr->setMirrorMap(mirrorMap);
    allTabPtr->setRuleStatuses(ruleStatuses);

    batchInProgress = true;
    connect(allTabPtr, &RepositoryTab::batchLoadingFinished, this, [this, gen] {
        onTabBatchFinished(gen);
    });

    allTabPtr->fillTableAsync(std::move(allRows), {});
}

/**
 * @brief Stores deferred checksum metadata when it belongs to the active load generation.
 * @param gen Generation token used to discard obsolete loads.
 * @param checksums Parsed repository checksum caches.
 */
void Klass::commitChecksumCache(const quint64 gen, QHash<QString, QHash<QString, ChecksumEntry> > checksums) const {
    if (gen != loadGeneration)
        return;
    packagesManager->setChecksumCache(std::move(checksums));
}

/**
 * @brief Marks the background worker as finished and triggers completion if no tabs are pending.
 * @param gen Generation token used to discard obsolete loads.
 */
void Klass::markWorkerFinished(const quint64 gen) {
    if (gen != loadGeneration)
        return;
    workerLoadFinished = true;
    if (!batchInProgress && queuedTabs.isEmpty())
        onAsyncLoadFinished();
}

/**
 * @brief Executes repository scanning, rule resolution, and tab preparation on the worker thread.
 * @param opts Load options and cancellation token for this generation.
 */
void Klass::runAsyncLoad(const TabLoadOptions &opts) {
    const std::atomic<bool> *cancel = opts.cancelFlag.get();
    if (KlassUtils::isCancelled(cancel))
        return;

    if (opts.reloadPackages) {
        packagesManager->loadPackages(false, cancel);
        Utils::releaseFreeMemory();
    }

    if (KlassUtils::isCancelled(cancel))
        return;

    const QList<RuleEntry> currentRules = RulesManager::loadRules();
    const auto &allOrphans = packagesManager->getOrphanPackages();
    const auto &repoMap = packagesManager->getAvailablePackages();
    const auto &sbMap = packagesManager->getAvailableSlackBuilds();
    const QSet<QString> &installedNames = packagesManager->getInstalledNames();

    const QMap<QString, QString> mMap = KlassUtils::collectMirrorMap(repoMap);

    QStringList sortedRepos = repoMap.keys();
    SlackUtils::sortRepositoryNames(sortedRepos);

    const QSet<QString> mergedIntoSlackware = KlassUtils::buildMergedOfficialSet(
        sortedRepos, opts.attachPatches, opts.attachTesting);
    const QSet<QString> activeSlackBuildTags = KlassUtils::collectActiveSlackBuildTags();
    auto orphans = KlassUtils::resolveOrphanPackages(allOrphans, repoMap, activeSlackBuildTags);

    const QList<const PkgInfo *> localAllPackages = KlassUtils::collectAllPackagePointers(repoMap, *orphans);
    const QHash<QString, QList<const PkgInfo *> > localGlobalByName = KlassUtils::buildGlobalByName(localAllPackages);

    QStringList sortedSbRepos;
    QMap<QString, QString> sbMirrorMap;
    QList<const SlackBuildInfo *> localAllSlackBuilds = KlassUtils::collectSlackBuilds(
        sbMap, sortedSbRepos, sbMirrorMap);

    QStringList allRepoNames = sortedRepos;
    allRepoNames.append(sortedSbRepos);

    const QHash<PkgKey, RuleSt> ruleStatuses = RulesManager::resolveStatuses(
        localAllPackages, currentRules, localAllSlackBuilds);

    if (KlassUtils::isCancelled(cancel))
        return;

    QList<PackageRowData> allRows = KlassUtils::buildAllPackagesRows(
        localAllPackages, ruleStatuses, localGlobalByName, installedNames,
        sbMap, opts.includeSlackBuildsInAll, cancel);

    if (KlassUtils::isCancelled(cancel))
        return;

    QMetaObject::invokeMethod(
        this, [this, gen = opts.generation, orphans = std::move(orphans), localAllPackages,
            localAllSlackBuilds = std::move(localAllSlackBuilds), localGlobalByName,
            allRepoNames = std::move(allRepoNames), allTabPtr = opts.allTab, mMap, ruleStatuses,
            allRows = std::move(allRows)]() mutable {
            commitInitialLoad(gen, std::move(orphans), localAllPackages, std::move(localAllSlackBuilds),
                              localGlobalByName, std::move(allRepoNames), allTabPtr, mMap, ruleStatuses,
                              std::move(allRows));
        }, Qt::QueuedConnection);

    QHash<QString, QList<const PkgInfo *> > pointersByTab = KlassUtils::groupPackagesByTab(
        localAllPackages, mergedIntoSlackware);

    for (const QString &repoName: std::as_const(sortedRepos)) {
        if (KlassUtils::isCancelled(cancel))
            return;

        if (mergedIntoSlackware.contains(repoName))
            continue;

        QList<const PkgInfo *> repoPointers = pointersByTab.take(repoName);
        if (repoPointers.isEmpty())
            continue;

        QueuedTabData tabData = KlassUtils::prepareBinaryTabData(
            repoName, repoName, repoMap.value(repoName).hasCategories, opts.attachTesting,
            mMap, ruleStatuses, localGlobalByName, installedNames, std::move(repoPointers));

        QMetaObject::invokeMethod(
            this, [this, gen = opts.generation, tabData = std::move(tabData)]() mutable {
                enqueuePreparedTab(gen, std::move(tabData));
            }, Qt::QueuedConnection);
    }

    for (const QString &sbRepoName: std::as_const(sortedSbRepos)) {
        if (KlassUtils::isCancelled(cancel))
            return;

        const SlackBuildRepoData &sbData = sbMap.value(sbRepoName);
        if (sbData.slackBuilds.isEmpty())
            continue;

        QueuedTabData tabData = KlassUtils::prepareSlackBuildTabData(sbRepoName, sbData, sbMirrorMap, ruleStatuses);

        QMetaObject::invokeMethod(
            this, [this, gen = opts.generation, tabData = std::move(tabData)]() mutable {
                enqueuePreparedTab(gen, std::move(tabData));
            }, Qt::QueuedConnection);
    }

    if (!KlassUtils::isCancelled(cancel)) {
        QueuedTabData othersTab =
                KlassUtils::prepareBinaryTabData(SLACK_OTHERS, tr("Others"), false,
                                                 opts.attachTesting, mMap, ruleStatuses, localGlobalByName,
                                                 installedNames, pointersByTab.take(SLACK_OTHERS));

        QMetaObject::invokeMethod(this, [this, gen = opts.generation, othersTab = std::move(othersTab)]() mutable {
            enqueuePreparedTab(gen, std::move(othersTab));
        }, Qt::QueuedConnection);
    }
    pointersByTab.clear();

    if (opts.reloadPackages && !KlassUtils::isCancelled(cancel)) {
        auto checksums = Packages::loadAllChecksums(repoMap.keys(), cancel);
        Utils::releaseFreeMemory();

        if (!KlassUtils::isCancelled(cancel)) {
            QMetaObject::invokeMethod(
                this, [this, gen = opts.generation, checksums = std::move(checksums)]() mutable {
                    commitChecksumCache(gen, std::move(checksums));
                }, Qt::QueuedConnection);
        }
    }

    QMetaObject::invokeMethod(this, [this, gen = opts.generation] { markWorkerFinished(gen); }, Qt::QueuedConnection);
}

/**
 * @brief Asynchronously loads packages and SlackBuilds and populates repository tabs sequentially.
 * @param reloadPackages True to reload database and local packages from disk inside the worker thread.
 */
void Klass::loadRepositoryTabs(const bool reloadPackages) {
    stopAsyncLoad();

    while (tabWidget->count() > 0) {
        const QWidget *tab = tabWidget->widget(0);
        tabWidget->removeTab(0);
        delete tab;
    }

    clearLoadedState();

    const QString initialSearch = searchBar->text().trimmed();
    const auto initialFilter = static_cast<StatusFilter>(statusFilterCombo->currentData().toInt());

    TabLoadOptions opts;
    opts.generation = loadGeneration;
    opts.reloadPackages = reloadPackages;
    opts.attachPatches = settingsManager && settingsManager->attachPatches();
    opts.attachTesting = settingsManager && settingsManager->attachTesting();
    opts.includeSlackBuildsInAll = settingsManager && settingsManager->includeSlackBuildsInAll();
    opts.cancelFlag = std::make_shared<std::atomic<bool> >(false);
    opts.allTab = createAllPackagesTab(initialSearch, initialFilter);
    loadCancelFlag = opts.cancelFlag;

    loadThread = QThread::create([this, opts = std::move(opts)] { runAsyncLoad(opts); });
    loadThread->start();
}

/**
 * @brief Adds a prepared tab to the sequential loading queue and starts it if idle.
 * @param gen Generation token used to discard obsolete loads.
 * @param tabData Prepared tab metadata and sorted rows.
 */
void Klass::enqueuePreparedTab(const quint64 gen, QueuedTabData tabData) {
    if (gen != loadGeneration)
        return;

    queuedTabs.append(std::move(tabData));
    if (!batchInProgress)
        startNextQueuedTab();
}

/**
 * @brief Creates the next queued tab in the tab widget and starts its batch population.
 */
void Klass::startNextQueuedTab() {
    if (batchInProgress || queuedTabs.isEmpty())
        return;

    QueuedTabData data = std::move(queuedTabs.first());
    queuedTabs.removeFirst();

    const quint64 gen = loadGeneration;
    batchInProgress = true;

    auto *tab = new RepositoryTab(tabWidget, data.hasCategories, packagesManager, data.isSlackBuild);
    tab->setProperty("repoName", data.repoKey);
    tab->setProperty("attachTesting", data.attachTestingEnabled);
    tab->setMirrorMap(data.mirrorMap);
    tab->setRuleStatuses(data.ruleStatuses);
    if (!data.isSlackBuild)
        tab->setGlobalPackages(&globalByName);
    connectTabSignals(tab);

    connect(tab, &RepositoryTab::batchLoadingFinished, this, [this, gen] {
        onTabBatchFinished(gen);
    });

    tabWidget->addTab(tab, data.tabTitle);

    if (const QString query = searchBar->text().trimmed(); !query.isEmpty())
        tab->setSearchFilter(query);

    if (const auto filter = static_cast<StatusFilter>(statusFilterCombo->currentData().toInt());
        filter != StatusFilter::All) {
        tab->setStatusFilter(filter);
    }

    tab->fillTableAsync(std::move(data.rows), data.sortedCategories);
}

/**
 * @brief Advances the sequential tab queue when the active tab finishes its batches.
 * @param gen Generation token used to discard obsolete callbacks.
 */
void Klass::onTabBatchFinished(const quint64 gen) {
    if (gen != loadGeneration)
        return;

    batchInProgress = false;

    if (!queuedTabs.isEmpty()) {
        startNextQueuedTab();
        return;
    }

    if (workerLoadFinished)
        onAsyncLoadFinished();
}

/**
 * @brief Finalizes status bar and memory reclamation once worker thread and all tab batches finish.
 */
void Klass::onAsyncLoadFinished() {
    if (!workerLoadFinished || batchInProgress || !queuedTabs.isEmpty())
        return;

    scanNewConfigFiles();
    Utils::releaseFreeMemory();
}

/**
 * @brief Reacts to changes in the search field, debouncing the per-tab filtering.
 * @param text The current content of the search bar.
 */
void Klass::onSearchTextChanged(const QString &text) const {
    if (text.trimmed().isEmpty()) {
        searchDebounceTimer->stop();
        for (int i = 0; i < tabWidget->count(); ++i) {
            if (const auto *tab = qobject_cast<RepositoryTab *>(tabWidget->widget(i)))
                tab->setSearchFilter(QString{});
        }
    } else {
        searchDebounceTimer->start();
    }
}

/**
 * @brief Constructs and shows the Settings dialog on demand.
 */
void Klass::onOpenSettings() {
    settingsDialog = new SettingsDialog(this);
    connect(settingsDialog, &SettingsDialog::settingsChanged, this, [this] { loadRepositoryTabs(false); });
    connect(settingsDialog, &SettingsDialog::adminConfigSaveRequested, this, &Klass::handleAdminConfigSaveRequested);
    settingsDialog->show();
}

/**
 * @brief Constructs and displays the mirror manager dialog on demand.
 */
void Klass::onOpenMirrorManager() {
    mirrorManager = new MirrorManager(this);

    connect(mirrorManager, &MirrorManager::mirrorChangeRequested, this, &Klass::handleMirrorChangeRequested);
    connect(mirrorManager, &MirrorManager::reposEnable, this, &Klass::handleReposEnable);
    connect(mirrorManager, &MirrorManager::reposRemoved, this, &Klass::handleReposRemoved);
    connect(mirrorManager, &MirrorManager::slackBuildMirrorChangeRequested, this,
            &Klass::handleSlackBuildMirrorChangeRequested);
    connect(mirrorManager, &MirrorManager::slackBuildReposEnable, this, &Klass::handleSlackBuildReposEnable);
    connect(mirrorManager, &MirrorManager::slackBuildReposRemoved, this, &Klass::handleSlackBuildReposRemoved);
    connect(mirrorManager, &MirrorManager::officialBranchesChanged, this, &Klass::handleOfficialBranchesChanged);
    connect(mirrorManager, &MirrorManager::repoVerificationChanged, this, &Klass::handleRepoVerificationChanged);
    connect(mirrorManager, &MirrorManager::dialogClosed, this, &Klass::onMirrorManagerClosed);

    mirrorManager->show();
}

/**
 * @brief Constructs and displays the rules manager dialog on demand.
 */
void Klass::onOpenRulesManager() {
    rulesManagerDialog = new RulesManagerDialog(this);
    rulesManagerDialog->setRepositories(cachedRepos);
    rulesManagerDialog->setPriorityRepositories(cachedRepos);
    rulesManagerDialog->loadRules(RulesManager::loadRules());

    connect(rulesManagerDialog, &RulesManagerDialog::ruleAdded, this, &Klass::handleAddRuleRequested);
    connect(rulesManagerDialog, &RulesManagerDialog::ruleRemoved, this, &Klass::handleDeleteRulesRequested);
    connect(rulesManagerDialog, &RulesManagerDialog::ruleEdited, this, &Klass::handleEditRuleRequested);

    rulesManagerDialog->show();
}

/**
 * @brief Constructs and shows the About dialog on demand.
 */
void Klass::onShowAbout() {
    auto *about = new About(this);
    about->show();
}

/**
 * @brief Constructs and shows the ChangeLog viewer dialog on demand.
 */
void Klass::onShowChangelog() {
    auto *logView = new ChangeLog(this);
    logView->show();
}

/**
 * @brief Handles the completion of the repository update process.
 */
void Klass::onUpdateFinished() {
    isUpdatingDatabase = false;
    isCheckingUpdates = false;
    lastUpdateFailed = false;
    hasPendingMirrorUpdate = false;
    settingsManager->pendingDatabaseUpdate(false);
    if (mirrorManager)
        mirrorManager->pendingUpdate(false);

    updateNotificationShown = false;
    emit databaseUpdateFinished();

    loadRepositoryTabs(true);
}

/**
 * @brief Handles repository database update failure and reflects the error on the status bar.
 * @param reason Human-readable error summary from helper.
 */
void Klass::onUpdateFailed(const QString &reason) {
    Q_UNUSED(reason)
    isUpdatingDatabase = false;
    isCheckingUpdates = false;
    lastUpdateFailed = true;
    updateStatusIndicator();
}

/**
 * @brief Handles user-initiated cancellation of database update.
 */
void Klass::onUpdateCancelled() {
    isUpdatingDatabase = false;
    isCheckingUpdates = false;
    updateStatusIndicator();
}

/**
 * @brief Handles transaction completion.
 */
void Klass::onTransactionFinished() {
    loadRepositoryTabs(true);
}

/**
 * @brief Resumes the interrupted/failed operation from where it stopped when the user clicks Retry.
 */
void Klass::onTerminalRetryRequested() const {
    if (lastTerminalAction == PendingAction::Update) {
        helper->setupHelper(PendingAction::UpdateResume);
    } else if (lastTerminalAction == PendingAction::ProcessTransaction) {
        if (pendingInstalls.isEmpty() && pendingUpdates.isEmpty() &&
            pendingReinstalls.isEmpty() && pendingRemoves.isEmpty() &&
            pendingBuilds.isEmpty() && pendingUpdateBuilds.isEmpty() &&
            pendingRebuilds.isEmpty()) {
            terminalDialog->close();
            return;
        }
        helper->setupHelper(PendingAction::ProcessTransaction);
    }
}

/**
 * @brief Prompts the user when verification fails or checksum/signature files are missing,
 *        offering in a single dialog to disable verification, remove the failing repository, or cancel.
 * @param alertType Alert identifier (CHECKSUM_SIG_ERROR, MISSING_CHECKSUM_FILE, MISSING_PKG_ASC, MISSING_PKG_CHECKSUM, PKG_SIG_ERROR).
 * @param repo Target repository name.
 * @param detail File or package name associated with the alert.
 */
void Klass::handleVerificationAlert(const QString &alertType, const QString &repo, const QString &detail) {
    QTimer::singleShot(0, this, [this, alertType, repo, detail] {
        QWidget *dlgParent = (terminalDialog && terminalDialog->isVisible())
                                 ? static_cast<QWidget *>(terminalDialog)
                                 : static_cast<QWidget *>(this);

        QString message;
        if (alertType == QLatin1String("CHECKSUM_SIG_ERROR")) {
            message = tr("Verification of CHECKSUMS signature failed.") + QStringLiteral("\n\n") +
                      tr("Repository") + QStringLiteral(": %1\n").arg(repo) +
                      tr("File") + QStringLiteral(": %1\n\n").arg(detail) +
                      tr("Choose what you want to do:");
        } else if (alertType == QLatin1String("MISSING_CHECKSUM_FILE")) {
            message = tr("No CHECKSUMS.md5 file was found.") + QStringLiteral("\n\n") +
                      tr("Repository") + QStringLiteral(": %1\n\n").arg(repo) +
                      tr("If you still want to use this repository, you can disable verification or remove it:");
        } else if (alertType == QLatin1String("MISSING_PKG_ASC")) {
            message = tr("No OpenPGP signature (.asc) was found.") + QStringLiteral("\n\n") +
                      tr("Package") + QStringLiteral(": %1\n").arg(detail) +
                      tr("Repository") + QStringLiteral(": %1\n\n").arg(repo) +
                      tr("Choose what you want to do:");
        } else if (alertType == QLatin1String("MISSING_PKG_CHECKSUM")) {
            message = tr("No checksum was found.") + QStringLiteral("\n\n") +
                      tr("Package") + QStringLiteral(": %1\n").arg(detail) +
                      tr("Repository") + QStringLiteral(": %1\n\n").arg(repo) +
                      tr("If you still want to use this package anyway, you can disable verification or remove the repository:");
        } else if (alertType == QLatin1String("PKG_SIG_ERROR")) {
            message = tr("OpenPGP signature verification failed.") + QStringLiteral("\n\n") +
                      tr("Package") + QStringLiteral(": %1\n").arg(detail) +
                      tr("Repository") + QStringLiteral(": %1\n\n").arg(repo) +
                      tr("Choose what you want to do:");
        } else {
            return;
        }

        const bool isOfficialBase = SlackUtils::isOfficialBase(repo) || SlackUtils::isPatchesRepo(repo);
        const bool canRemoveRepo = !repo.isEmpty() && !isOfficialBase;

        QMessageBox msgBox(QMessageBox::Warning, tr("Verification Alert"), message, QMessageBox::NoButton, dlgParent);
        QPushButton *disableBtn = msgBox.addButton(tr("Disable Verification"), QMessageBox::AcceptRole);
        QPushButton *removeBtn = canRemoveRepo
                                     ? msgBox.addButton(tr("Remove Repository"), QMessageBox::DestructiveRole)
                                     : nullptr;
        QPushButton *cancelBtn = msgBox.addButton(tr("Cancel"), QMessageBox::RejectRole);
        msgBox.setDefaultButton(disableBtn);
        msgBox.exec();

        const QAbstractButton *clicked = msgBox.clickedButton();
        if (!clicked || clicked == cancelBtn)
            return;

        if (clicked == removeBtn) {
            auto purgeRepoFromQueue = [&](QList<PendingPkg> &list) {
                QList<PendingPkg> removed;
                list.removeIf([&](const PendingPkg &p) {
                    if (p.repoName == repo) {
                        removed.append(p);
                        return true;
                    }
                    return false;
                });
                notifyAllTabsBatch(removed, PkgStatus::Reset);
            };
            purgeRepoFromQueue(pendingInstalls);
            purgeRepoFromQueue(pendingUpdates);
            purgeRepoFromQueue(pendingReinstalls);
            purgeRepoFromQueue(pendingRemoves);

            if (repo == SLACKBUILD_OFFICIAL) {
                pendingSlackBuildUrl.clear();
                hasPendingSlackBuildUrl = true;
                helper->setupHelper(PendingAction::SetSlackBuildMirror);
            } else if (SlackUtils::isOfficialSubBranch(repo)) {
                Mirrors::OfficialBranches branches = Mirrors::loadOfficialBranches();
                if (SlackUtils::isPastureRepo(repo)) branches.pasture = false;
                else if (SlackUtils::isTestingRepo(repo)) branches.testing = false;
                else if (SlackUtils::isExtraRepo(repo)) branches.extra = false;
                pendingOfficialBranches = branches;
                helper->setupHelper(PendingAction::SetOfficialBranches);
            } else {
                bool isThirdPartySlackBuild = false;
                for (const auto &sb: Mirrors::listActiveSlackBuilds()) {
                    if (sb.name == repo) {
                        isThirdPartySlackBuild = true;
                        break;
                    }
                }

                if (isThirdPartySlackBuild) {
                    pendingSlackBuildDisable = {repo};
                    helper->setupHelper(PendingAction::DisableSlackBuildRepo);
                } else {
                    pendingRepoDisable = {repo};
                    helper->setupHelper(PendingAction::DisableRepo);
                }
            }
            return;
        }

        if (!SlackUtils::isOfficialRepo(repo) && !repo.isEmpty()) {
            RepoVerificationEntry entry = RepoVerificationManager::getVerification(repo);
            if (alertType == QLatin1String("CHECKSUM_SIG_ERROR")) {
                entry.verifyChecksumSig = false;
            } else if (alertType == QLatin1String("MISSING_CHECKSUM_FILE")) {
                entry.verifyChecksumSig = false;
                entry.verifyChecksum = false;
            } else if (alertType == QLatin1String("MISSING_PKG_ASC") ||
                       alertType == QLatin1String("PKG_SIG_ERROR")) {
                entry.verifySig = false;
            } else if (alertType == QLatin1String("MISSING_PKG_CHECKSUM")) {
                entry.verifyChecksum = false;
            }

            pendingRepoVerification = entry;
            helper->setupHelper(PendingAction::SetRepoVerification);
        } else {
            AdminConfigManager cfg;
            if (alertType == QLatin1String("CHECKSUM_SIG_ERROR") ||
                alertType == QLatin1String("MISSING_PKG_ASC") ||
                alertType == QLatin1String("PKG_SIG_ERROR")) {
                cfg.setVerifySignature(false);
            } else if (alertType == QLatin1String("MISSING_PKG_CHECKSUM")) {
                cfg.setVerifyChecksum(false);
            } else if (alertType == QLatin1String("MISSING_CHECKSUM_FILE")) {
                cfg.setVerifySignature(false);
                cfg.setVerifyChecksum(false);
            }

            pendingAdminConfigPayload = cfg.serializePayload();
            helper->setupHelper(PendingAction::SaveAdminConfig);
        }
    });
}

/**
 * @brief Handles a request to change the active repository mirror.
 * @param url The URL of the new official mirror to be applied.
 */
void Klass::handleMirrorChangeRequested(const QString &url) {
    pendingMirrorUrl = url;
    helper->setupHelper(PendingAction::SetMirror);
}

/**
 * @brief Handles a request to enable a set of third-party repositories.
 * @param entries List of third-party mirror configurations to be enabled.
 */
void Klass::handleReposEnable(const QList<Mirrors::MirrorPlusEntry> &entries) {
    pendingRepoEnable = entries;
    helper->setupHelper(PendingAction::EnableRepo);
}

/**
 * @brief Handles a request to remove or disable third-party repositories.
 * @param names List of third-party repository names to be disabled.
 */
void Klass::handleReposRemoved(const QStringList &names) {
    pendingRepoDisable = names;
    helper->setupHelper(PendingAction::DisableRepo);
}

/**
 * @brief Handles a request to set or update the official SlackBuild repository URL.
 * @param url The URL of the official SlackBuild repository.
 */
void Klass::handleSlackBuildMirrorChangeRequested(const QString &url) {
    pendingSlackBuildUrl = url;
    hasPendingSlackBuildUrl = true;
    helper->setupHelper(PendingAction::SetSlackBuildMirror);
}

/**
 * @brief Handles a request to enable third-party SlackBuild repositories.
 * @param entries List of third-party SlackBuild entries to add/update.
 */
void Klass::handleSlackBuildReposEnable(const QList<Mirrors::SlackBuildRepoEntry> &entries) {
    pendingSlackBuildEnable = entries;
    helper->setupHelper(PendingAction::EnableSlackBuildRepo);
}

/**
 * @brief Handles a request to remove third-party SlackBuild repositories.
 * @param names List of third-party SlackBuild repository names to remove.
 */
void Klass::handleSlackBuildReposRemoved(const QStringList &names) {
    pendingSlackBuildDisable = names;
    helper->setupHelper(PendingAction::DisableSlackBuildRepo);
}

/**
 * @brief Handles changes to official secondary branches (Pasture, Testing, Extra).
 * @param branches Struct containing the updated boolean flags for each branch.
 */
void Klass::handleOfficialBranchesChanged(const Mirrors::OfficialBranches &branches) {
    pendingOfficialBranches = branches;
    helper->setupHelper(PendingAction::SetOfficialBranches);
}

/**
 * @brief Handles changes to signature and checksum verification rules for a repository.
 * @param entry The verification configuration parameters for the target repository.
 */
void Klass::handleRepoVerificationChanged(const RepoVerificationEntry &entry) {
    pendingRepoVerification = entry;
    helper->setupHelper(PendingAction::SetRepoVerification);
}

/**
 * @brief Cleans up databases of disabled official branches and refreshes status when the mirror manager closes.
 */
void Klass::onMirrorManagerClosed() {
    if (mirrorManager && mirrorManager->pendingUpdate()) {
        hasPendingMirrorUpdate = true;
        settingsManager->pendingDatabaseUpdate(true);
        updateStatusIndicator();
    }
}

/**
 * @brief Slot triggered when the update action is requested.
 */
void Klass::onUpdate() {
    const bool hasAnyRepo = !Mirrors::activeOne().url.isEmpty() ||
                            !Mirrors::listActive().isEmpty() ||
                            !Mirrors::activeSlackBuild().isEmpty() ||
                            !Mirrors::listActiveSlackBuilds().isEmpty();

    if (!hasAnyRepo) {
        QMessageBox::warning(this, tr("Configuration Required"),
                             tr("Enable at least one mirror or SlackBuild repository to update."));
        return;
    }

    if (const bool hasPending = hasPendingMirrorUpdate || lastUpdateFailed ||
                                (mirrorManager && mirrorManager->pendingUpdate());
        !updateNotificationShown && !hasPending) {
        const QMessageBox::StandardButton reply = QMessageBox::question(
            this,
            tr("Update Database"),
            tr("No update notification was received. Would you like to update the database anyway?"),
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply == QMessageBox::No)
            return;
    }

    helper->setupHelper(PendingAction::Update);
}

/**
 * @brief Handles the request to add a new exception or priority rule.
 * @param addRule The RuleEntry object containing the rule details to be added.
 */
void Klass::handleAddRuleRequested(const RuleEntry &addRule) {
    rule = addRule;
    helper->setupHelper(PendingAction::AddRule);
}

/**
 * @brief Handles the request to delete an existing exception or priority rule.
 * @param rules The RuleEntry list containing the rule details to be deleted.
 */
void Klass::handleDeleteRulesRequested(const QList<RuleEntry> &rules) {
    pendingRules = rules;
    helper->setupHelper(PendingAction::DeleteRule);
}

/**
 * @brief Handles the request to edit an existing exception or priority rule.
 * @param oldRule The rule as it currently exists.
 * @param newRule The rule's new values.
 */
void Klass::handleEditRuleRequested(const RuleEntry &oldRule, const RuleEntry &newRule) {
    rule = oldRule;
    edit = newRule;
    helper->setupHelper(PendingAction::EditRule);
}

/**
 * @brief Handles the request to persist administrative configurations to /etc/klass/klass.conf.
 * @param payload The serialized configuration string containing administrative settings and flags.
 */
void Klass::handleAdminConfigSaveRequested(const QString &payload) {
    pendingAdminConfigPayload = payload;
    helper->setupHelper(PendingAction::SaveAdminConfig);
}

/**
 * @brief Handles helper readiness and dispatches the pending action.
 */
void Klass::onHelperReady() {
    Debug::msg("Helper is ready", "Klass");

    if (const PendingAction pending = helper->pendingAct();
        pending == PendingAction::Update || pending == PendingAction::UpdateResume) {
        lastTerminalAction = PendingAction::Update;
        lastUpdateFailed = false;
        isUpdatingDatabase = true;
        updateStatusIndicator();
        terminalDialog->resetTerminal();
        terminalDialog->setWindowTitle(tr("Update Slackware Database"));
        terminalDialog->setOperationRequest(true);
        terminalDialog->show();
        helper->socket()->write(
            (pending == PendingAction::UpdateResume ? Protocol::UPDATE_RESUME : Protocol::UPDATE) +
            Protocol::SEP);
    } else if (pending == PendingAction::SetMirror && !pendingMirrorUrl.isEmpty()) {
        helper->socket()->write(Protocol::SET_MIRROR + pendingMirrorUrl.toUtf8() + Protocol::SEP);
        pendingMirrorUrl.clear();
    } else if (pending == PendingAction::EnableRepo && !pendingRepoEnable.isEmpty()) {
        QStringList parts;
        for (const auto &[name, url]: pendingRepoEnable)
            parts << name + "=" + url;
        helper->socket()->write(Protocol::ENABLE_REPOS + parts.join(';').toUtf8() + Protocol::SEP);
        pendingRepoEnable.clear();
    } else if (pending == PendingAction::DisableRepo && !pendingRepoDisable.isEmpty()) {
        helper->socket()->write(Protocol::DISABLE_REPOS + pendingRepoDisable.join(';').toUtf8() + Protocol::SEP);
        pendingRepoDisable.clear();
    } else if (pending == PendingAction::SetSlackBuildMirror && hasPendingSlackBuildUrl) {
        helper->socket()->write(Protocol::SET_SLACKBUILD_MIRROR + pendingSlackBuildUrl.toUtf8() + Protocol::SEP);
        pendingSlackBuildUrl.clear();
        hasPendingSlackBuildUrl = false;
    } else if (pending == PendingAction::EnableSlackBuildRepo && !pendingSlackBuildEnable.isEmpty()) {
        QStringList parts;
        for (const auto &[name, url, tag]: pendingSlackBuildEnable) {
            parts << (tag.isEmpty()
                          ? name + QLatin1Char('=') + url
                          : name + QLatin1Char('=') + url + QLatin1Char('|') + tag);
        }
        helper->socket()->write(Protocol::ENABLE_SLACKBUILD_REPOS + parts.join(';').toUtf8() + Protocol::SEP);
        pendingSlackBuildEnable.clear();
    } else if (pending == PendingAction::DisableSlackBuildRepo && !pendingSlackBuildDisable.isEmpty()) {
        helper->socket()->write(
            Protocol::DISABLE_SLACKBUILD_REPOS + pendingSlackBuildDisable.join(';').toUtf8() + Protocol::SEP);
        pendingSlackBuildDisable.clear();
    } else if (pending == PendingAction::AddRule) {
        helper->socket()->write(Protocol::ADD_RULE + rule.toIpcString().toUtf8() + Protocol::SEP);
    } else if (pending == PendingAction::ApplyRules) {
        helper->socket()->write(Protocol::APPLY_RULES + RuleEntry::serializeList(pendingRulesToRemove) + '\x1F' +
                                RuleEntry::serializeList(pendingRules) + Protocol::SEP);
        pendingRulesToRemove.clear();
        pendingRules.clear();
    } else if (pending == PendingAction::DeleteRule) {
        helper->socket()->write(Protocol::DEL_RULES + RuleEntry::serializeList(pendingRules) + Protocol::SEP);
        pendingRules.clear();
    } else if (pending == PendingAction::EditRule) {
        helper->socket()->write(Protocol::EDIT_RULE + rule.toIpcString().toUtf8() + '\x1F' +
                                edit.toIpcString().toUtf8() + Protocol::SEP);
    } else if (pending == PendingAction::ProcessTransaction) {
        lastTerminalAction = PendingAction::ProcessTransaction;
        terminalDialog->resetTerminal();
        terminalDialog->setWindowTitle(tr("Processing Packages"));
        terminalDialog->setOperationRequest(true);
        terminalDialog->show();

        QByteArray payload = Protocol::TRANSACTION;
        if (!pendingBuilds.isEmpty() || !pendingUpdateBuilds.isEmpty() || !pendingRebuilds.isEmpty()) {
            const QString effectiveGlobal = hasPendingSlackBuildGlobalEnv
                                                ? pendingSlackBuildGlobalEnv
                                                : AdminConfigManager().slackBuildGlobalEnv();
            payload += QByteArray("GLOBAL_SB_ENV=") + effectiveGlobal.toUtf8().toBase64() + ';';
        }
        if (!pendingInstalls.isEmpty())
            payload += QByteArray("INSTALL=") + TransactionPkg::serializeList(pendingInstalls) + ';';
        if (!pendingUpdates.isEmpty())
            payload += QByteArray("UPDATE=") + TransactionPkg::serializeList(pendingUpdates) + ';';
        if (!pendingReinstalls.isEmpty())
            payload += QByteArray("REINSTALL=") + TransactionPkg::serializeList(pendingReinstalls) + ';';
        if (!pendingRemoves.isEmpty())
            payload += QByteArray("REMOVE=") + TransactionPkg::serializeList(pendingRemoves) + ';';
        if (!pendingBuilds.isEmpty())
            payload += QByteArray("BUILD=") + TransactionPkg::serializeList(pendingBuilds) + ';';
        if (!pendingUpdateBuilds.isEmpty())
            payload += QByteArray("UPDATE_BUILD=") + TransactionPkg::serializeList(pendingUpdateBuilds) + ';';
        if (!pendingRebuilds.isEmpty())
            payload += QByteArray("REBUILD=") + TransactionPkg::serializeList(pendingRebuilds) + ';';

        helper->socket()->write(payload + Protocol::SEP);
    } else if (pending == PendingAction::SetOfficialBranches) {
        const QByteArray payload = Protocol::SET_OFFICIAL_BRANCHES +
                                   QStringLiteral("pasture=%1;testing=%2;extra=%3")
                                   .arg(pendingOfficialBranches.pasture
                                            ? QStringLiteral("true")
                                            : QStringLiteral("false"),
                                        pendingOfficialBranches.testing
                                            ? QStringLiteral("true")
                                            : QStringLiteral("false"),
                                        pendingOfficialBranches.extra
                                            ? QStringLiteral("true")
                                            : QStringLiteral("false"))
                                   .toUtf8() +
                                   Protocol::SEP;
        helper->socket()->write(payload);
    } else if (pending == PendingAction::SetRepoVerification) {
        const QByteArray payload = Protocol::SET_REPO_VERIFICATION +
                                   QStringLiteral("%1,%2,%3,%4,%5")
                                   .arg(pendingRepoVerification.repo,
                                        pendingRepoVerification.verifySig
                                            ? QStringLiteral("true")
                                            : QStringLiteral("false"),
                                        pendingRepoVerification.verifyChecksumSig
                                            ? QStringLiteral("true")
                                            : QStringLiteral("false"),
                                        pendingRepoVerification.verifyChecksum
                                            ? QStringLiteral("true")
                                            : QStringLiteral("false"),
                                        pendingRepoVerification.preferredChecksum)
                                   .toUtf8() +
                                   Protocol::SEP;
        helper->socket()->write(payload);
    } else if (pending == PendingAction::SaveAdminConfig && !pendingAdminConfigPayload.isEmpty()) {
        helper->socket()->write(Protocol::SET_ADMIN_CONFIG + pendingAdminConfigPayload.toUtf8() + Protocol::SEP);
        pendingAdminConfigPayload.clear();
    } else if (pending == PendingAction::ResolveNewConfig && !pendingNewConfigPayload.isEmpty()) {
        helper->socket()->write(Protocol::RESOLVE_NEW_CONFIG + pendingNewConfigPayload.toUtf8() + Protocol::SEP);
        pendingNewConfigPayload.clear();
    }
    helper->setPendingAct(PendingAction::None);
}

/**
 * @brief Clears staged helper payloads when authentication is canceled or helper fails to connect.
 */
void Klass::onHelperFailed() {
    if (isUpdatingDatabase) {
        isUpdatingDatabase = false;
        lastUpdateFailed = true;
        updateStatusIndicator();
    }
    pendingRules.clear();
    pendingRulesToRemove.clear();
    pendingMirrorUrl.clear();
    pendingRepoEnable.clear();
    pendingRepoDisable.clear();
    pendingSlackBuildUrl.clear();
    hasPendingSlackBuildUrl = false;
    pendingSlackBuildEnable.clear();
    pendingSlackBuildDisable.clear();
    pendingAdminConfigPayload.clear();
    pendingNewConfigPayload.clear();
}

/**
 * @brief Updates UI and pending-update status only after the helper commits the official mirror.
 */
void Klass::onMirrorUpdated() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Updates UI and pending-update status only after the helper enables third-party repositories.
 */
void Klass::onReposEnabled() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Updates UI and pending-update status only after the helper disables third-party repositories.
 */
void Klass::onReposDisabled() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Updates UI and pending-update status after the helper commits the official SlackBuild URL.
 */
void Klass::onSlackBuildMirrorUpdated() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Updates UI and pending-update status after the helper enables third-party SlackBuild repositories.
 */
void Klass::onSlackBuildReposEnabled() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Updates UI and pending-update status after the helper disables third-party SlackBuild repositories.
 */
void Klass::onSlackBuildReposDisabled() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Updates branch checkboxes and pending-update status only after helper persists official branches.
 */
void Klass::onOfficialBranchesUpdated() {
    hasPendingMirrorUpdate = true;
    settingsManager->pendingDatabaseUpdate(true);
    if (mirrorManager) {
        mirrorManager->populate();
        mirrorManager->pendingUpdate(true);
    }
    updateStatusIndicator();
}

/**
 * @brief Reloads administrative widgets in SettingsDialog once helper persists /etc/klass/klass.conf.
 */
void Klass::onAdminConfigSaved() const {
    if (settingsDialog)
        settingsDialog->syncAdminConfig();
}

/**
 * @brief Displays an indicator on the status bar when an update is available.
 */
void Klass::onUpdateAvailable() {
    isCheckingUpdates = false;

    if (updateNotificationShown)
        return;

    updateNotificationShown = true;
    updateStatusIndicator();
}

/**
 * @brief Intercepts the close event to manage window geometry persistence.
 * @param event The QCloseEvent instance.
 */
void Klass::closeEvent(QCloseEvent *event) {
    if (!this->isMaximized())
        settingsManager->windowGeometry(this->geometry());

    event->accept();
}

/**
 * @brief Monitors window state changes for persistence management.
 * @param event The QEvent instance representing the change.
 */
void Klass::changeEvent(QEvent *event) {
    if (event->type() == QEvent::WindowStateChange) {
        switch (this->windowState()) {
            case Qt::WindowNoState:
                Debug::msg("Restoring program window", "Klass");
                settingsManager->windowMaximize(false);
                break;
            case Qt::WindowMaximized:
                Debug::msg("Maximizing program window", "Klass");
                settingsManager->windowGeometry(this->geometry());
                settingsManager->windowMaximize(true);
                break;
            default: ;
        }
    }
    QWidget::changeEvent(event);
}
