/**
 * @file RepositoryTab.cpp
 * @brief Interface providing a split-pane layout for categories, package lists, and details panel.
 */

#include <QHeaderView>
#include <QtConcurrent>

#include <CenterDelegate.hpp>
#include <ContextMenu.hpp>
#include <Debug.hpp>
#include <Icon.hpp>
#include <RepoUtils.hpp>
#include <RepositoryTab.hpp>
#include <RepositoryTabUtils.hpp>

#include <algorithm>

/**
 * @brief Constructs a new Repository Tab.
 * @param parent The parent widget.
 * @param isvisible Controls whether the category navigation tree is displayed.
 * @param packagesManager Pointer to the single instance managing system and repository packages.
 * @param isSlackBuildTab True when this tab displays SlackBuild entries instead of binary packages.
 */
RepositoryTab::RepositoryTab(QWidget *parent, const bool isvisible, Packages *packagesManager,
                             const bool isSlackBuildTab)
    : QWidget(parent), packagesManager(packagesManager), showCategories(isvisible), isSlackBuild(isSlackBuildTab) {
    this->setAttribute(Qt::WA_StaticContents);

    catModel = new QStandardItemModel(this);
    catModel->setHorizontalHeaderLabels({tr("Categories")});
    catList = new TreeWidget(this);
    catList->setModel(catModel);
    catList->setMaximumWidth(300);
    catList->setVisible(isvisible);
    catList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(catList, &TreeWidget::clicked, this, &RepositoryTab::onCategoryClicked);

    packageModel = new PackageTableModel(this);
    proxyModel = new CategoryFilterProxyModel(this);
    proxyModel->setSourceModel(packageModel);

    packageTable = new TableView();
    packageTable->setShowHorizontalGrid(true);
    packageTable->setModel(proxyModel);
    packageTable->setItemDelegateForColumn(0, new CenterDelegate(packageTable));
    packageTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    connect(packageTable, &QTableView::customContextMenuRequested, this, &RepositoryTab::showContextMenu);
    connect(packageTable->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &RepositoryTab::onSelectionChanged);

    versionDelegate = new VersionComboBoxDelegate(packageTable);
    connect(versionDelegate, &VersionComboBoxDelegate::versionChanged, this, &RepositoryTab::onVersionChanged);
    packageTable->setItemDelegateForColumn(2, versionDelegate);

    setupActions();
    infoText = new TextEdit(this);

    auto *infoTextW = new QWidget();
    auto *infoTextL = new QHBoxLayout(infoTextW);
    infoTextL->setContentsMargins(5, 4, 5, 5);
    infoTextL->addWidget(infoText);

    fileModel = new QStringListModel(this);
    fileList = new TreeWidget(this);
    fileList->setModel(fileModel);
    fileList->setRootIsDecorated(false);
    fileList->setHeaderHidden(true);
    fileList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    fileList->header()->setStretchLastSection(false);
    fileList->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    fileList->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    auto *filelistW = new QWidget();
    auto *filelistL = new QHBoxLayout(filelistW);
    filelistL->setContentsMargins(5, 4, 5, 5);
    filelistL->addWidget(fileList);

    readmeCombo = new QComboBox(this);
    readmeCombo->setVisible(false);

    readmeText = new TextEdit(this);
    readmeText->setLineWrapMode(QTextEdit::WidgetWidth);

    auto *readmeW = new QWidget();
    auto *readmeL = new QVBoxLayout(readmeW);
    readmeL->setContentsMargins(5, 4, 5, 5);
    readmeL->setSpacing(4);
    readmeL->addWidget(readmeCombo);
    readmeL->addWidget(readmeText);

    detailsTab = new QTabWidget();
    detailsTab->addTab(infoTextW, tr("Info"));
    detailsTab->addTab(filelistW, tr("Files"));
    detailsTab->addTab(readmeW, tr("README"));
    detailsTab->setTabVisible(2, isSlackBuild);
    detailsTab->setMinimumWidth(250);

    detailsController = new PackageDetailsController(
        packagesManager, detailsTab, infoText, fileModel, readmeCombo, readmeText, this);

    splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(12);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(catList);
    splitter->addWidget(packageTable);
    splitter->addWidget(detailsTab);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    splitter->setStretchFactor(2, 1);

    layout = new QVBoxLayout(this);
    layout->addWidget(splitter);

    loadWatcher = new QFutureWatcher<PreparedTabResult>(this);
    connect(loadWatcher, &QFutureWatcher<PreparedTabResult>::finished, this, &RepositoryTab::onAsyncDataReady);
}

/**
 * @brief Destructor ensuring any pending background preparation completes safely before tearing down.
 */
RepositoryTab::~RepositoryTab() {
    ++loadGeneration;
    if (loadWatcher) {
        if (loadWatcher->isRunning())
            loadWatcher->waitForFinished();
    }
    nameRowIndex.clear();
}

/**
 * @brief Creates context menu and shortcut actions appropriate for binary, SlackBuild, and mixed tabs.
 */
void RepositoryTab::setupActions() {
    const Icon::IconManager icon;

    unselectAct = new QAction(icon.getIcon(Icon::Id::Unselect, QPalette().color(QPalette::Dark)), tr("Unselect"),
                              this);
    unselectAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    unselectAct->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(unselectAct);
    connect(unselectAct, &QAction::triggered, this, &RepositoryTab::onUnselectShortcut);

    unselectAllAct = new QAction(icon.getIcon(Icon::Id::Unselect, QPalette().color(QPalette::Dark)),
                                 tr("Unselect All"), this);
    unselectAllAct->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    unselectAllAct->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(unselectAllAct);
    connect(unselectAllAct, &QAction::triggered, this, &RepositoryTab::unselectAllRequested);

    removeAction = new QAction(icon.getIcon(Icon::Id::MarkRemove, COLOR_RED), tr("Remove"), this);
    removeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    removeAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(removeAction);
    connect(removeAction, &QAction::triggered, this, &RepositoryTab::onRemoveShortcut);

    refreshListAction = new QAction(icon.getIcon(Icon::Id::Update), tr("Refresh Package List"), this);
    refreshListAction->setShortcut(QKeySequence(Qt::Key_F5));
    refreshListAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(refreshListAction);
    connect(refreshListAction, &QAction::triggered, this, &RepositoryTab::refreshRequested);

    lockAction = new QAction(icon.getIcon(Icon::Id::MarkBlock, COLOR_YELLOW), tr("Lock"), this);
    lockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
    lockAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(lockAction);
    connect(lockAction, &QAction::triggered, this, &RepositoryTab::onLockShortcut);

    priorityAct = new QAction(icon.getIcon(Icon::Id::MarkPriority, COLOR_PURPLE), tr("Prioritize"), this);
    priorityAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_P));
    priorityAct->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(priorityAct);
    connect(priorityAct, &QAction::triggered, this, &RepositoryTab::onPrioritizeShortcut);

    buildAction = new QAction(icon.getIcon(Icon::Id::MarkInstall, COLOR_GREEN), tr("Build"), this);
    connect(buildAction, &QAction::triggered, this, &RepositoryTab::onBuildShortcut);

    updateBuildAction = new QAction(icon.getIcon(Icon::Id::MarkUpdate, COLOR_PURPLE), tr("Update Build"), this);
    connect(updateBuildAction, &QAction::triggered, this, &RepositoryTab::onUpdateBuildShortcut);

    rebuildAction = new QAction(icon.getIcon(Icon::Id::MarkReinstall, COLOR_BLUE), tr("Rebuild"), this);
    connect(rebuildAction, &QAction::triggered, this, &RepositoryTab::onRebuildShortcut);

    if (isSlackBuild) {
        buildAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
        buildAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        packageTable->addAction(buildAction);

        updateBuildAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_U));
        updateBuildAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        packageTable->addAction(updateBuildAction);

        rebuildAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
        rebuildAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        packageTable->addAction(rebuildAction);
        return;
    }

    installAction = new QAction(icon.getIcon(Icon::Id::MarkInstall, COLOR_GREEN), tr("Install"), this);
    installAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    installAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(installAction);
    connect(installAction, &QAction::triggered, this, &RepositoryTab::onInstallShortcut);

    upgradeAction = new QAction(icon.getIcon(Icon::Id::MarkUpdate, COLOR_PURPLE), tr("Upgrade"), this);
    upgradeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_U));
    upgradeAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(upgradeAction);
    connect(upgradeAction, &QAction::triggered, this, &RepositoryTab::onUpgradeShortcut);

    reinstallAction = new QAction(icon.getIcon(Icon::Id::MarkReinstall, COLOR_BLUE), tr("Reinstall"), this);
    reinstallAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    reinstallAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(reinstallAction);
    connect(reinstallAction, &QAction::triggered, this, &RepositoryTab::onReinstallShortcut);

    rollbackAction = new QAction(icon.getIcon(Icon::Id::MarkRollback, COLOR_ORANGE), tr("Rollback"), this);
    rollbackAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    rollbackAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    packageTable->addAction(rollbackAction);
    connect(rollbackAction, &QAction::triggered, this, &RepositoryTab::onRollbackShortcut);
}

/**
 * @brief Filters the package table rows based on the selected category item.
 * @param index The tree widget item that was clicked, containing the category text.
 */
void RepositoryTab::onCategoryClicked(const QModelIndex &index) const {
    if (!index.isValid() || !index.parent().isValid()) {
        proxyModel->setCategoryFilter(QString{});
    } else {
        proxyModel->setCategoryFilter(index.data(Qt::DisplayRole).toString());
    }
}

/**
 * @brief Handles version selection changes from the VersionComboBoxDelegate.
 * @param pIndex Model index of the cell being edited.
 * @param vIndex Selected index in the version dropdown.
 */
void RepositoryTab::onVersionChanged(const QModelIndex &pIndex, const int vIndex) const {
    if (!pIndex.isValid())
        return;

    const QModelIndex index = proxyModel->mapToSource(pIndex);
    const int row = index.row();
    if (row < 0 || row >= packageModel->rowCount())
        return;

    auto &rowData = packageModel->rowAt(row);

    if (const auto &pkgList = rowData.pkgList; vIndex >= 0 && vIndex < pkgList.size()) {
        const PkgInfo *nPkg = pkgList[vIndex];
        const PkgInfo *metaPkgPtr{};
        const PkgInfo *slackwarePkgPtr{};
        bool rowHasPriorityWinner = false;

        for (const auto *pkg: pkgList) {
            if (!pkg->isInstalled && !metaPkgPtr)
                metaPkgPtr = pkg;
            if (!slackwarePkgPtr && SlackUtils::isOfficialBase(pkg->repoName))
                slackwarePkgPtr = pkg;
            if (ruleStatuses.value({pkg->name, pkg->version, pkg->repoName}, RuleSt::Normal) == RuleSt::Prioritized)
                rowHasPriorityWinner = true;
        }

        const PkgInfo &metaPkg = metaPkgPtr ? *metaPkgPtr : *nPkg;
        const QString categorySource = slackwarePkgPtr ? slackwarePkgPtr->category : metaPkg.category;
        const RuleSt status = ruleStatuses.value({nPkg->name, nPkg->version, nPkg->repoName}, RuleSt::Normal);
        const PkgStatus pendingStatus = rowData.pendingStatus;

        PkgStatus packageState;
        if (status == RuleSt::Excluded) {
            packageState = PkgStatus::Excluded;
        } else if ((pendingStatus == PkgStatus::PendingUpdate || pendingStatus == PkgStatus::PendingRollback) &&
                   (nPkg->isInstalled || nPkg->version == rowData.targetVersion)) {
            packageState = pendingStatus;
        } else if (pendingStatus != PkgStatus::Reset && nPkg->version == rowData.targetVersion) {
            packageState = pendingStatus;
        } else if (nPkg->isInstalled) {
            packageState = PkgStatus::Installed;
        } else {
            packageState = PkgStatus::Available;
        }

        rowData.status = packageState;
        rowData.isPrioritized = rowHasPriorityWinner;
        rowData.version = nPkg->version;
        rowData.description = metaPkg.description;
        rowData.category = categorySource;
        rowData.isInstalled = nPkg->isInstalled;
        const QSet<QString> *instNames = packagesManager ? &packagesManager->getInstalledNames() : nullptr;
        rowData.hasUpdate = status != RuleSt::Excluded &&
                            RepositoryTabUtils::computeHasUpdate(rowData.pkgList, globalByName, instNames);
        QString targetRepoName = nPkg->repoName;
        if (nPkg->isInstalled) {
            for (const auto *pkg: pkgList) {
                if (!pkg->isInstalled && pkg->version == nPkg->version) {
                    targetRepoName = pkg->repoName;
                    break;
                }
            }
        }
        rowData.repoName = targetRepoName;

        packageModel->notifyRowChanged(row);

        const int neededWidth = packageTable->fontMetrics().horizontalAdvance(nPkg->version) + 52;
        if (neededWidth > packageTable->columnWidth(2))
            packageTable->resizeColumnToContents(2);

        Debug::msg("Package version changed to", "RepositoryTab", {DColor::Cyan, nPkg->version});
    }

    const QModelIndex proxyTarget0 = proxyModel->mapFromSource(packageModel->index(row, 0));
    const QModelIndex proxyTarget3 = proxyModel->mapFromSource(packageModel->index(row, 3));

    if (proxyTarget0.isValid()) {
        packageTable->selectionModel()->select(
            proxyTarget0,
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows
        );

        QItemSelection sel;
        sel.select(proxyTarget0, proxyTarget3);
        onSelectionChanged(sel, QItemSelection());
    }
}

/**
 * @brief Forwards the selected row to PackageDetailsController to update Info and Files panels.
 * @param selected Newly selected ranges.
 * @param deselected Unselected ranges.
 */
void RepositoryTab::onSelectionChanged(const QItemSelection &selected, const QItemSelection &deselected) const {
    (void) deselected;
    if (selected.indexes().isEmpty()) return;

    const QModelIndex sourceIndex = proxyModel->mapToSource(selected.indexes().first());
    const int row = sourceIndex.row();
    if (row < 0 || row >= packageModel->rowCount()) return;

    const auto &rowData = packageModel->rowAt(row);
    detailsController->showDetails(rowData, this->property("repoName").toString(),
                                   mirrorMap, rowData.isSlackBuild);
}

/**
 * @brief Thread-safe helper that groups packages and constructs sorted table rows off the GUI thread.
 * @param pkgs List of package pointers belonging to the target repository tab.
 * @param repoContext Repository context name (or ALL_REPOSITORIES).
 * @param ruleStatuses Pre-resolved rule statuses map.
 * @param globalByName Optional global lookup map for unmerged official hierarchy updates.
 * @param installedNames Optional set of package names currently installed on the system.
 * @param outSortedCategories Optional output list receiving sorted category names.
 * @return Pre-sorted list of PackageRowData ready for model swap.
 */
QList<PackageRowData> RepositoryTab::buildTableRows(const QList<const PkgInfo *> &pkgs,
                                                    const QString &repoContext,
                                                    const QHash<PkgKey, RuleSt> &ruleStatuses,
                                                    const QHash<QString, QList<const PkgInfo *> > *globalByName,
                                                    const QSet<QString> *installedNames,
                                                    QStringList *outSortedCategories) {
    const bool isMultiple = (repoContext == ALL_REPOSITORIES);

    auto statusOf = [&](const PkgInfo *p) -> RuleSt {
        return ruleStatuses.value({p->name, p->version, p->repoName}, RuleSt::Normal);
    };

    QHash<QPair<QString, QString>, QList<const PkgInfo *> > groupedPackages;
    groupedPackages.reserve(pkgs.size());

    for (const auto *pkg: pkgs)
        groupedPackages[{isMultiple ? pkg->repoName : QString{}, pkg->name}].append(pkg);

    QSet<QString> categories;
    QList<PackageRowData> rows;
    rows.reserve(groupedPackages.size());

    for (const QList<const PkgInfo *> &pkgVersions: std::as_const(groupedPackages)) {
        if (pkgVersions.isEmpty())
            continue;

        const PkgInfo *installedPkg{};
        const PkgInfo *metaPkg{};
        const PkgInfo *prioritizedPkg{};
        const PkgInfo *slackwarePkg{};

        for (const auto *pkg: pkgVersions) {
            if (!prioritizedPkg && statusOf(pkg) == RuleSt::Prioritized)
                prioritizedPkg = pkg;
            if (pkg->isInstalled && !installedPkg)
                installedPkg = pkg;
            if (!pkg->isInstalled && !metaPkg)
                metaPkg = pkg;
            if (!slackwarePkg && SlackUtils::isOfficialBase(pkg->repoName))
                slackwarePkg = pkg;
        }

        if (!metaPkg)
            metaPkg = installedPkg ? installedPkg : pkgVersions.first();

        const PkgInfo &mPkg = *metaPkg;
        const PkgInfo &dPkg = prioritizedPkg
                                  ? *prioritizedPkg
                                  : installedPkg
                                        ? *installedPkg
                                        : *pkgVersions.first();
        const QString categorySource = slackwarePkg ? slackwarePkg->category : mPkg.category;

        const RuleSt dStatus = statusOf(&dPkg);
        const bool isExcluded = dStatus == RuleSt::Excluded;
        const bool rowHasPriorityWinner = prioritizedPkg != nullptr;

        PackageRowData row;
        row.status = isExcluded
                         ? PkgStatus::Excluded
                         : dPkg.isInstalled
                               ? PkgStatus::Installed
                               : PkgStatus::Available;
        row.isPrioritized = rowHasPriorityWinner;
        row.name = dPkg.name;
        row.version = dPkg.version;
        row.description = mPkg.description;
        row.category = categorySource;
        row.isInstalled = dPkg.isInstalled;

        QString initialRepo = dPkg.repoName;
        if (dPkg.isInstalled) {
            for (const auto *p: pkgVersions) {
                if (!p->isInstalled && p->version == dPkg.version) {
                    initialRepo = p->repoName;
                    break;
                }
            }
        }
        row.repoName = initialRepo;
        row.pkgList = pkgVersions;
        row.hasUpdate = !isExcluded && RepositoryTabUtils::computeHasUpdate(row.pkgList, globalByName, installedNames);
        rows.append(std::move(row));

        if (outSortedCategories && !categorySource.isEmpty())
            categories.insert(categorySource);
    }

    std::ranges::sort(rows, [](const PackageRowData &a, const PackageRowData &b) {
        return QString::compare(a.name, b.name, Qt::CaseSensitive) < 0;
    });

    if (outSortedCategories) {
        *outSortedCategories = categories.values();
        outSortedCategories->sort();
    }

    return rows;
}

/**
 * @brief Thread-safe helper that converts parsed SlackBuild entries into sorted table rows off the GUI thread.
 * @param slackBuilds List of SlackBuildInfo entries belonging to the target SlackBuild repository.
 * @param ruleStatuses Pre-resolved rule statuses map.
 * @param outSortedCategories Optional output list receiving sorted category names.
 * @return Pre-sorted list of PackageRowData ready for model swap.
 */
QList<PackageRowData> RepositoryTab::buildSlackBuildTableRows(const QList<SlackBuildInfo> &slackBuilds,
                                                              const QHash<PkgKey, RuleSt> &ruleStatuses,
                                                              QStringList *outSortedCategories) {
    QSet<QString> categories;
    QList<PackageRowData> rows;
    rows.reserve(slackBuilds.size());

    for (const auto &sb: slackBuilds) {
        const QString displayVersion = (sb.isInstalled && !sb.installedVersion.isEmpty())
                                           ? sb.installedVersion
                                           : sb.version;
        const RuleSt rStatus = ruleStatuses.value({sb.name, displayVersion, sb.repoName}, RuleSt::Normal);
        const bool isExcluded = (rStatus == RuleSt::Excluded);

        PackageRowData row;
        row.status = isExcluded
                         ? PkgStatus::Excluded
                         : sb.isInstalled
                               ? PkgStatus::Installed
                               : PkgStatus::Available;
        row.isPrioritized = (rStatus == RuleSt::Prioritized);
        row.name = sb.name;
        row.version = displayVersion;
        row.description = sb.description;
        row.category = sb.category;
        row.repoName = sb.repoName;
        row.isInstalled = sb.isInstalled;
        row.isSlackBuild = true;
        row.hasUpdate = false;
        rows.append(std::move(row));

        if (outSortedCategories && !sb.category.isEmpty())
            categories.insert(sb.category);
    }

    std::ranges::sort(rows, [](const PackageRowData &a, const PackageRowData &b) {
        return QString::compare(a.name, b.name, Qt::CaseSensitive) < 0;
    });

    if (outSortedCategories) {
        *outSortedCategories = categories.values();
        outSortedCategories->sort();
    }

    return rows;
}

/**
 * @brief Prepares lookup index and payload asynchronously on a worker thread before swapping into the model once.
 * @param rows Pre-built and pre-sorted list of package rows.
 * @param sortedCategories Sorted list of category names for the navigation tree.
 */
void RepositoryTab::fillTableAsync(QList<PackageRowData> rows, const QStringList &sortedCategories) {
    const quint64 gen = ++loadGeneration;
    columnsNeedResize = true;

    const bool buildCats = showCategories;
    auto future = QtConcurrent::run(
        [gen, rows = std::move(rows), sortedCategories, buildCats]() mutable -> PreparedTabResult {
            PreparedTabResult res;
            res.generation = gen;

            res.nameRowIndex.reserve(static_cast<int>(rows.size()));
            for (int i = 0; i < rows.size(); ++i)
                res.nameRowIndex.insert(rows.at(i).name, i);

            res.rows = std::move(rows);
            if (buildCats)
                res.sortedCategories = sortedCategories;

            return res;
        });

    loadWatcher->setFuture(future);
}

/**
 * @brief Commits asynchronously prepared rows into the model in one atomic swap and resizes columns once if needed.
 */
void RepositoryTab::onAsyncDataReady() {
    PreparedTabResult res = loadWatcher->result();
    if (res.generation != loadGeneration)
        return;

    if (showCategories) {
        catList->setUpdatesEnabled(false);
        catModel->clear();
        catModel->setHorizontalHeaderLabels({tr("Categories")});

        auto *root = new QStandardItem(tr("Overview")); // NOLINT
        for (const QString &cat: std::as_const(res.sortedCategories))
            root->appendRow(new QStandardItem(cat));
        catModel->appendRow(root);
        catList->expandAll();
        catList->setUpdatesEnabled(true);
    }

    packageTable->block();
    proxyModel->setDynamicSortFilter(false);
    packageTable->setSortingEnabled(false);
    packageTable->horizontalHeader()->setSortIndicator(1, Qt::AscendingOrder);

    packageModel->setRows(std::move(res.rows));
    nameRowIndex = std::move(res.nameRowIndex);

    proxyModel->setDynamicSortFilter(true);
    proxyModel->setSkipNextSort(true);
    packageTable->setSortingEnabled(true);
    proxyModel->setSkipNextSort(false);

    if (columnsNeedResize && proxyModel->rowCount() > 0) {
        packageTable->resizeColumnToContents(0);
        packageTable->resizeColumnToContents(1);
        packageTable->resizeColumnToContents(2);
        columnsNeedResize = false;
    }

    packageTable->ublock();
    emit batchLoadingFinished();
}

/**
 * @brief Resolves candidate package records for installation or upgrade evaluation.
 * @param pkg Name of the target package to resolve.
 * @param fallback List of fallback package pointers used when primary resolution yields no match.
 * @return List of candidate PkgInfo pointers prioritized for installation or update.
 */
QList<const PkgInfo *> RepositoryTab::resolveCand(const QString &pkg, const QList<const PkgInfo *> &fallback) const {
    bool rowIsHierarchy = false;
    for (const auto *pkgPtr: fallback) {
        if (SlackUtils::isHierarchyRepo(pkgPtr->repoName)) {
            rowIsHierarchy = true;
            break;
        }
    }

    if (!rowIsHierarchy || !globalByName)
        return fallback;

    const auto it = globalByName->find(pkg);
    if (it == globalByName->end())
        return fallback;

    QList<const PkgInfo *> hierarchyOnly;
    hierarchyOnly.reserve(it.value().size());
    for (const auto *pkgPtr: it.value()) {
        if (SlackUtils::isHierarchyRepo(pkgPtr->repoName))
            hierarchyOnly.append(pkgPtr);
    }

    return hierarchyOnly;
}

/**
 * @brief Constructs a pending package descriptor with resolved mirror and download URLs.
 * @param pkg Name of the package.
 * @param ver Version string of the target package.
 * @param repo Name of the repository hosting the package.
 * @return Fully initialized PendingPkg structure containing package metadata and URLs.
 */
PendingPkg RepositoryTab::createPendingPackage(const QString &pkg, const QString &ver, const QString &repo) const {
    PendingPkg pending;
    pending.name = pkg;
    pending.version = ver;
    pending.repoName = repo;

    QString baseMirror = mirrorMap.value(repo, QString{});
    if (!baseMirror.isEmpty() && !baseMirror.endsWith(u'/'))
        baseMirror += u'/';

    const ChecksumEntry pkgEntry = packagesManager->getChecksumEntry(
        repo, pending.name, pending.version, FileFormat::Package);

    const int slashIdx = static_cast<int>(pkgEntry.relativePath.indexOf(u'/'));
    pending.category = slashIdx != -1 ? pkgEntry.relativePath.left(slashIdx) : QStringLiteral("Others");

    pending.fullDownloadUrl = baseMirror + pkgEntry.relativePath;
    pending.md5sum = pkgEntry.md5;

    const ChecksumEntry ascEntry = packagesManager->getChecksumEntry(
        repo, pending.name, pending.version, FileFormat::Asc);
    pending.ascUrl = !ascEntry.relativePath.isEmpty() ? (baseMirror + ascEntry.relativePath) : QString{};
    pending.ascMd5sum = ascEntry.md5;

    return pending;
}

/**
 * @brief Constructs a pending SlackBuild descriptor from parsed SlackBuild metadata.
 * @param sb Parsed SlackBuildInfo metadata.
 * @param repo Repository name hosting the SlackBuild.
 * @return Initialized PendingPkg descriptor with architecture-appropriate source download and MD5.
 */
PendingPkg RepositoryTab::createPendingSlackBuild(const SlackBuildInfo &sb, const QString &repo) const {
    PendingPkg pending;
    pending.name = sb.name;
    pending.version = sb.version;
    pending.repoName = repo;
    pending.category = sb.category;
    pending.isSlackBuild = true;

    const bool useX86_64 = RepoUtils::detectArch() == QLatin1String("x86_64") && !sb.downloadX86_64.isEmpty();
    pending.fullDownloadUrl = useX86_64 ? sb.downloadX86_64 : sb.download;
    pending.md5sum = useX86_64 ? sb.md5sumX86_64 : sb.md5sum;

    const auto &sbRepo = packagesManager->getAvailableSlackBuilds().value(repo);
    pending.sbBaseUrl = sbRepo.mirrorUrl;
    pending.sbLocation = sb.location;
    pending.sbFiles = sb.files;
    pending.sbTag = sbRepo.tag;

    return pending;
}

/**
 * @brief Resolves the best available update candidate for a given package among repository entries.
 * @param pkg Name of the package to resolve.
 * @param list List of candidate PkgInfo pointers associated with the package.
 * @return PendingPkg structure representing the optimal update target.
 */
PendingPkg RepositoryTab::resolveBestUpdate(const QString &pkg, const QList<const PkgInfo *> &list) const {
    const QList<const PkgInfo *> candidates = resolveCand(pkg, list);

    const PkgInfo *installedCandidate = nullptr;
    for (const auto *pkgPtr: candidates) {
        if (pkgPtr->isInstalled) {
            installedCandidate = pkgPtr;
            break;
        }
    }

    if (!installedCandidate && SlackUtils::isOfficialBase(this->property("repoName").toString()) && globalByName) {
        if (const auto it = globalByName->find(pkg); it != globalByName->end()) {
            for (const auto *p: it.value()) {
                if (!p->isInstalled || SlackUtils::isHierarchyRepo(p->repoName))
                    continue;

                const RuleSt status = ruleStatuses.value({p->name, p->version, p->repoName}, RuleSt::Normal);
                if (status == RuleSt::Excluded || status == RuleSt::Prioritized)
                    continue;

                installedCandidate = p;
                break;
            }
        }
    }

    if (!installedCandidate ||
        ruleStatuses.value({installedCandidate->name, installedCandidate->version, installedCandidate->repoName},
                           RuleSt::Normal) == RuleSt::Excluded) {
        return PendingPkg{};
    }

    const PkgInfo *bestCand = nullptr;
    int maxPriority = -1;

    for (const auto *p: candidates) {
        if (p->isInstalled ||
            ruleStatuses.value({p->name, p->version, p->repoName}, RuleSt::Normal) == RuleSt::Excluded) {
            continue;
        }

        if (const int priority = RepositoryTabUtils::repoPriority(p->repoName); priority > maxPriority) {
            maxPriority = priority;
            bestCand = p;
        } else if (priority == maxPriority && bestCand &&
                   RepositoryTabUtils::isVersionNewer(p->version, bestCand->version)) {
            bestCand = p;
        }
    }

    if (bestCand) {
        const int installedPriority = RepositoryTabUtils::repoPriority(installedCandidate->repoName);
        const bool isHigherPriority = maxPriority > installedPriority;
        const bool isSamePriorityNewVersion =
                maxPriority == installedPriority &&
                bestCand->version != installedCandidate->version &&
                RepositoryTabUtils::isVersionNewer(bestCand->version, installedCandidate->version);
        if (!isHigherPriority && !isSamePriorityNewVersion)
            bestCand = nullptr;
    }

    if (!bestCand)
        return PendingPkg{};

    PendingPkg pending = createPendingPackage(bestCand->name, bestCand->version, bestCand->repoName);
    pending.previousVersion = installedCandidate->version;
    return pending;
}

/**
 * @brief Resolves a rollback candidate to the base Slackware repository when a package
 *        is currently installed from Slackware-Patches or Slackware-Testing.
 * @param pkg Package base name.
 * @param list Candidate PkgInfo pointers belonging to the table row.
 * @return PendingPkg targeting SLACK_OFICIAL if rollback is eligible, or empty PendingPkg otherwise.
 */
PendingPkg RepositoryTab::resolveRollback(const QString &pkg, const QList<const PkgInfo *> &list) const {
    const QString tabRepo = this->property("repoName").toString();
    if (tabRepo != ALL_REPOSITORIES && !SlackUtils::isHierarchyRepo(tabRepo))
        return PendingPkg{};

    bool rowHasHierarchy = false;
    for (const auto *p: list) {
        if (SlackUtils::isHierarchyRepo(p->repoName)) {
            rowHasHierarchy = true;
            break;
        }
    }
    if (!rowHasHierarchy)
        return PendingPkg{};

    const QList<const PkgInfo *> *sourceList = &list;
    if (globalByName) {
        if (const auto it = globalByName->constFind(pkg); it != globalByName->constEnd())
            sourceList = &it.value();
    }

    const PkgInfo *installedUpdate = nullptr;
    const PkgInfo *baseSlackware = nullptr;

    for (const auto *p: *sourceList) {
        if (!SlackUtils::isHierarchyRepo(p->repoName))
            continue;

        if (ruleStatuses.value({p->name, p->version, p->repoName}, RuleSt::Normal) == RuleSt::Excluded)
            continue;

        if (p->isInstalled && (SlackUtils::isPatchesRepo(p->repoName) || SlackUtils::isTestingRepo(p->repoName))) {
            installedUpdate = p;
        } else if (!p->isInstalled && SlackUtils::isOfficialBase(p->repoName)) {
            baseSlackware = p;
        }
    }

    if (!installedUpdate || !baseSlackware || baseSlackware->version == installedUpdate->version)
        return PendingPkg{};

    PendingPkg pending = createPendingPackage(baseSlackware->name, baseSlackware->version, baseSlackware->repoName);
    pending.previousVersion = installedUpdate->version;
    return pending;
}

/**
 * @brief Returns true if @p rowData is eligible to roll back to the base Slackware repository.
 * @param rowData Row snapshot to evaluate.
 * @return True if rollback candidate exists, false otherwise.
 */
bool RepositoryTab::canRollbackRow(const PackageRowData &rowData) const {
    if (rowData.isSlackBuild || rowData.status == PkgStatus::Excluded || rowData.pkgList.isEmpty())
        return false;

    return !resolveRollback(rowData.name, rowData.pkgList).name.isEmpty();
}

/**
 * @brief Scans every binary row currently in this tab and resolves an available update, if any, for each.
 * @return List of PendingPkg update entries resolved for this tab.
 */
QList<PendingPkg> RepositoryTab::collectAvailableUpdates() const {
    if (isSlackBuild)
        return {};

    QList<PendingPkg> updates;
    const int count = packageModel->rowCount();
    updates.reserve(100);

    for (int row = 0; row < count; ++row) {
        const auto &rowData = packageModel->rowAt(row);
        if (rowData.isSlackBuild || rowData.status == PkgStatus::Excluded || rowData.pkgList.isEmpty())
            continue;

        if (PendingPkg update = resolveBestUpdate(rowData.name, rowData.pkgList); !update.name.isEmpty())
            updates.append(std::move(update));
    }

    return updates;
}

/**
 * @brief Lists every package available in the official hierarchy (Slackware/Patches/Testing).
 * @return List of PendingPkg entries representing not-yet-installed official packages.
 */
QList<PendingPkg> RepositoryTab::collectNewInstalls() const {
    QList<PendingPkg> installs;
    if (isSlackBuild || !globalByName)
        return installs;

    const QSet<QString> &installedNames = packagesManager->getInstalledNames();

    for (auto [pkgName, pkgList]: std::as_const(*globalByName).asKeyValueRange()) {
        if (installedNames.contains(pkgName))
            continue;

        const PkgInfo *bestCand = nullptr;
        int maxPriority = -1;

        for (const auto *pkg: pkgList) {
            if (pkg->isInstalled || !SlackUtils::isHierarchyRepo(pkg->repoName) ||
                ruleStatuses.value({pkg->name, pkg->version, pkg->repoName}, RuleSt::Normal) == RuleSt::Excluded) {
                continue;
            }

            if (const int priority = RepositoryTabUtils::repoPriority(pkg->repoName); priority > maxPriority) {
                maxPriority = priority;
                bestCand = pkg;
            }
        }

        if (bestCand)
            installs.append(createPendingPackage(bestCand->name, bestCand->version, bestCand->repoName));
    }

    return installs;
}

/**
 * @brief Shows the context menu for the repository tab at the given position, adapting to binary/SlackBuild selection.
 * @param pos The local coordinates where the context menu should be displayed.
 */
void RepositoryTab::showContextMenu(const QPoint &pos) {
    const QModelIndexList selectedRows = packageTable->selectionModel()->selectedRows();
    if (selectedRows.isEmpty())
        return;

    bool hasSlackBuildRow = false;
    bool hasBinaryRow = false;
    bool hasRollbackCandidate = false;
    bool anyLockable = false;
    bool anyMenuLocked = false;
    bool anyPrioritizable = false;
    bool anyMenuPrioritized = false;

    const QString currentRepoContext = this->property("repoName").toString();
    const QList<RuleEntry> currentRules = RulesManager::loadRules();

    for (const QModelIndex &proxyIdx: selectedRows) {
        const int row = proxyModel->mapToSource(proxyIdx).row();
        if (row < 0 || row >= packageModel->rowCount())
            continue;
        const auto &rowData = packageModel->rowAt(row);
        if (rowData.isSlackBuild) {
            hasSlackBuildRow = true;
        } else {
            hasBinaryRow = true;
            if (!hasRollbackCandidate && canRollbackRow(rowData))
                hasRollbackCandidate = true;
        }

        const QString repo = !rowData.repoName.isEmpty() ? rowData.repoName : currentRepoContext;
        const bool isMenuLocked = !findMenuLockRule(rowData.name, repo, currentRules).rule.isEmpty();
        const bool isMenuPrioritized = !findMenuPriorityRule(rowData, currentRepoContext, currentRules).rule.isEmpty();

        if (rowData.status != PkgStatus::Excluded)
            anyLockable = true;
        else if (isMenuLocked)
            anyMenuLocked = true;

        if (rowData.isPrioritized) {
            if (isMenuPrioritized)
                anyMenuPrioritized = true;
        } else if (rowData.status == PkgStatus::Excluded && isMenuPrioritized && !isMenuLocked) {
            anyMenuPrioritized = true;
        } else if (rowData.status != PkgStatus::Excluded || isMenuLocked) {
            anyPrioritizable = true;
        }
    }

    if (anyMenuLocked && !anyLockable) {
        lockAction->setText(tr("Unlock"));
        lockAction->setEnabled(true);
    } else {
        lockAction->setText(tr("Lock"));
        lockAction->setEnabled(anyLockable);
    }

    if (anyMenuPrioritized && !anyPrioritizable) {
        priorityAct->setText(tr("Deprioritize"));
        priorityAct->setEnabled(true);
    } else {
        priorityAct->setText(tr("Prioritize"));
        priorityAct->setEnabled(anyPrioritizable);
    }

    ContextMenu menu(this);
    if (isSlackBuild || (hasSlackBuildRow && !hasBinaryRow)) {
        menu.addAction(buildAction);
        menu.addAction(updateBuildAction);
        menu.addAction(rebuildAction);
        menu.addAction(removeAction);
        menu.addSeparator();
        ContextMenu *generalMenu = menu.addContextMenu(tr("General Actions"));
        generalMenu->addAction(refreshListAction);
        ContextMenu *adminMenu = menu.addContextMenu(tr("Administrative Actions"));
        adminMenu->addAction(lockAction);
        adminMenu->addAction(priorityAct);
    } else {
        if (hasBinaryRow) {
            menu.addAction(installAction);
            menu.addAction(upgradeAction);
            menu.addAction(reinstallAction);
            if (hasRollbackCandidate)
                menu.addAction(rollbackAction);
        }
        if (hasSlackBuildRow) {
            if (hasBinaryRow)
                menu.addSeparator();
            menu.addAction(buildAction);
            menu.addAction(updateBuildAction);
            menu.addAction(rebuildAction);
        }
        menu.addAction(removeAction);
        menu.addSeparator();
        ContextMenu *generalMenu = menu.addContextMenu(tr("General Actions"));
        generalMenu->addAction(refreshListAction);
        ContextMenu *adminMenu = menu.addContextMenu(tr("Administrative Actions"));
        adminMenu->addAction(lockAction);
        adminMenu->addAction(priorityAct);
    }
    menu.addSeparator();
    menu.addAction(unselectAct);
    menu.addAction(unselectAllAct);
    menu.exec(packageTable->viewport()->mapToGlobal(pos));

    lockAction->setText(tr("Lock"));
    lockAction->setEnabled(true);
    priorityAct->setText(tr("Prioritize"));
    priorityAct->setEnabled(true);
}

/**
 * @brief Runs @p cmd against every currently-selected row and emits the resulting batches.
 * @param cmd Which action to run.
 */
void RepositoryTab::executeCommand(const ActionType cmd) {
    if (cmd == ActionType::Build || cmd == ActionType::UpdateBuild || cmd == ActionType::Rebuild) {
        executeSlackBuildCommand(cmd);
        return;
    }

    if (isSlackBuild && cmd != ActionType::Lock && cmd != ActionType::Prioritize) {
        executeSlackBuildCommand(cmd);
        return;
    }

    const QModelIndexList selectedProxyIndexes = packageTable->selectionModel()->selectedRows();
    if (selectedProxyIndexes.isEmpty())
        return;

    QSet<int> selectedSourceRows;
    selectedSourceRows.reserve(selectedProxyIndexes.size());

    bool hasSlackBuildRow = false;
    for (const QModelIndex &proxyIdx: selectedProxyIndexes) {
        const int srcRow = proxyModel->mapToSource(proxyIdx).row();
        selectedSourceRows.insert(srcRow);
        if (srcRow >= 0 && srcRow < packageModel->rowCount() && packageModel->rowAt(srcRow).isSlackBuild)
            hasSlackBuildRow = true;
    }

    if (hasSlackBuildRow) {
        if (cmd == ActionType::Install)
            executeSlackBuildCommand(ActionType::Build);
        else if (cmd == ActionType::Update)
            executeSlackBuildCommand(ActionType::UpdateBuild);
        else if (cmd == ActionType::Reinstall)
            executeSlackBuildCommand(ActionType::Rebuild);
        else if (cmd == ActionType::Remove || cmd == ActionType::Unselect)
            executeSlackBuildCommand(cmd);
    }

    const QString currentRepoContext = this->property("repoName").toString();
    const QList<RuleEntry> currentRules =
            (cmd == ActionType::Lock || cmd == ActionType::Prioritize) ? RulesManager::loadRules() : QList<RuleEntry>{};

    bool shouldUnlock = false;
    bool shouldDeprioritize = false;

    if (cmd == ActionType::Lock) {
        bool anyLockable = false;
        bool anyMenuLocked = false;

        for (const int row: selectedSourceRows) {
            if (row < 0 || row >= packageModel->rowCount())
                continue;

            const auto &rowData = packageModel->rowAt(row);
            const QString repo = !rowData.repoName.isEmpty() ? rowData.repoName : currentRepoContext;

            if (rowData.status != PkgStatus::Excluded)
                anyLockable = true;
            else if (!findMenuLockRule(rowData.name, repo, currentRules).rule.isEmpty())
                anyMenuLocked = true;
        }

        shouldUnlock = anyMenuLocked && !anyLockable;
    } else if (cmd == ActionType::Prioritize) {
        bool anyPrioritizable = false;
        bool anyMenuPrioritized = false;

        for (const int row: selectedSourceRows) {
            if (row < 0 || row >= packageModel->rowCount())
                continue;

            const auto &rowData = packageModel->rowAt(row);
            const QString repo = !rowData.repoName.isEmpty() ? rowData.repoName : currentRepoContext;
            const bool isMenuLocked = !findMenuLockRule(rowData.name, repo, currentRules).rule.isEmpty();
            const bool isMenuPrioritized = !findMenuPriorityRule(rowData, currentRepoContext, currentRules).rule.
                    isEmpty();

            if (rowData.isPrioritized) {
                if (isMenuPrioritized)
                    anyMenuPrioritized = true;
            } else if (rowData.status == PkgStatus::Excluded && isMenuPrioritized && !isMenuLocked) {
                anyMenuPrioritized = true;
            } else if (rowData.status != PkgStatus::Excluded || isMenuLocked) {
                anyPrioritizable = true;
            }
        }

        shouldDeprioritize = anyMenuPrioritized && !anyPrioritizable;
    }

    QList<PendingPkg> installBatch, updateBatch, reinstallBatch, rollbackBatch, removeBatch, unselectBatch;
    QList<PendingPkg> lockBatch, unlockBatch, priorityBatch, deprioritizeBatch;
    QSet<QString> addedToInstall, addedRuleKeys;

    for (const int row: selectedSourceRows) {
        if (row < 0 || row >= packageModel->rowCount())
            continue;

        const auto &rowData = packageModel->rowAt(row);
        const QString pkg = rowData.name;
        const QString ver = rowData.version;
        QString repo = rowData.repoName;
        if (repo.isEmpty())
            repo = currentRepoContext;

        if (cmd == ActionType::Lock) {
            if (shouldUnlock) {
                if (const RuleEntry lockRule = findMenuLockRule(pkg, repo, currentRules); !lockRule.rule.isEmpty()) {
                    if (const QString key = pkg + u'|' + lockRule.repo; !addedRuleKeys.contains(key)) {
                        addedRuleKeys.insert(key);
                        PendingPkg unlockPending;
                        unlockPending.name = pkg;
                        unlockPending.version = ver;
                        unlockPending.repoName = lockRule.repo;
                        unlockPending.rulePattern = lockRule.rule;
                        unlockBatch.append(std::move(unlockPending));
                    }
                }
                continue;
            }

            if (rowData.status == PkgStatus::Excluded)
                continue;

            if (rowData.pendingStatus != PkgStatus::Reset) {
                PendingPkg unselectPending;
                unselectPending.name = pkg;
                unselectPending.version = !rowData.targetVersion.isEmpty() ? rowData.targetVersion : ver;
                unselectPending.repoName = !rowData.targetRepo.isEmpty() ? rowData.targetRepo : repo;
                unselectPending.isSlackBuild = rowData.isSlackBuild;
                unselectBatch.append(std::move(unselectPending));
            }

            const QString lockRepo = SlackUtils::isOfficialRepo(repo) ? OFFICIAL_REPOSITORIES : repo;
            if (lockRepo.isEmpty() || lockRepo == ALL_REPOSITORIES)
                continue;

            if (const QString key = pkg + u'|' + lockRepo; !addedRuleKeys.contains(key)) {
                addedRuleKeys.insert(key);
                PendingPkg lockPending;
                lockPending.name = pkg;
                lockPending.version = ver;
                lockPending.repoName = lockRepo;
                lockPending.rulePattern = QStringLiteral("^%1$").arg(QRegularExpression::escape(pkg));
                lockBatch.append(std::move(lockPending));
            }
            continue;
        }

        if (cmd == ActionType::Prioritize) {
            if (shouldDeprioritize) {
                if (const RuleEntry priRule = findMenuPriorityRule(rowData, currentRepoContext, currentRules);
                    !priRule.rule.isEmpty()) {
                    if (const QString key = pkg + u'|' + priRule.repo; !addedRuleKeys.contains(key)) {
                        addedRuleKeys.insert(key);
                        PendingPkg depriPending;
                        depriPending.name = pkg;
                        depriPending.version = ver;
                        depriPending.repoName = priRule.repo;
                        depriPending.rulePattern = priRule.rule;
                        deprioritizeBatch.append(std::move(depriPending));
                    }
                }
                continue;
            }

            if (rowData.isPrioritized || repo.isEmpty() || repo == ALL_REPOSITORIES)
                continue;

            const bool isMenuLocked = !findMenuLockRule(pkg, repo, currentRules).rule.isEmpty();
            if (rowData.status == PkgStatus::Excluded && !isMenuLocked)
                continue;

            if (const QString key = pkg + u'|' + repo; !addedRuleKeys.contains(key)) {
                addedRuleKeys.insert(key);
                PendingPkg priorityPending;
                priorityPending.name = pkg;
                priorityPending.version = ver;
                priorityPending.repoName = repo;
                priorityPending.rulePattern = QStringLiteral("^%1$").arg(QRegularExpression::escape(pkg));
                priorityBatch.append(std::move(priorityPending));
            }
            continue;
        }

        if (rowData.isSlackBuild)
            continue;

        const bool isInstalled = rowData.isInstalled;
        const auto &pkgList = rowData.pkgList;

        if (cmd == ActionType::Unselect) {
            if (rowData.pendingStatus == PkgStatus::Reset)
                continue;

            PendingPkg pending;
            pending.name = pkg;
            pending.version = !rowData.targetVersion.isEmpty() ? rowData.targetVersion : ver;
            pending.repoName = !rowData.targetRepo.isEmpty() ? rowData.targetRepo : repo;
            unselectBatch.append(std::move(pending));
            continue;
        }

        if (rowData.status == PkgStatus::Excluded)
            continue;

        if (cmd == ActionType::Remove) {
            if (!isInstalled) continue;
            PendingPkg pending;
            pending.name = pkg;
            pending.version = ver;
            pending.repoName = repo;
            removeBatch.append(std::move(pending));
            continue;
        }

        if (cmd == ActionType::Reinstall) {
            if (!isInstalled) continue;
            if (packagesManager->getChecksumEntry(repo, pkg, ver, FileFormat::Package).relativePath.isEmpty())
                continue;

            reinstallBatch.append(createPendingPackage(pkg, ver, repo));
            continue;
        }

        if (cmd == ActionType::Rollback) {
            if (PendingPkg rb = resolveRollback(pkg, pkgList); !rb.name.isEmpty())
                rollbackBatch.append(std::move(rb));
            continue;
        }

        if (cmd == ActionType::Install) {
            if (isInstalled) continue;

            const QList<const PkgInfo *> candidates = resolveCand(pkg, pkgList);
            bool installedElsewhere = false;
            for (const auto *pkgPtr: candidates) {
                if (pkgPtr->isInstalled) {
                    installedElsewhere = true;
                    break;
                }
            }
            if (installedElsewhere)
                continue;

            const PkgInfo *bestCandidate = nullptr;
            int maxPriority = -1;

            for (const auto *pkgPtr: candidates) {
                if (!pkgPtr->isInstalled) {
                    if (const int priority = RepositoryTabUtils::repoPriority(pkgPtr->repoName);
                        priority > maxPriority) {
                        maxPriority = priority;
                        bestCandidate = pkgPtr;
                    }
                }
            }

            const QString targetName = bestCandidate ? bestCandidate->name : pkg;
            const QString targetVersion = bestCandidate ? bestCandidate->version : ver;
            const QString targetRepo = bestCandidate ? bestCandidate->repoName : repo;

            addInstallWithDependencies(targetName, targetVersion, targetRepo, addedToInstall, installBatch);
            continue;
        }

        if (cmd == ActionType::Update) {
            if (PendingPkg update = resolveBestUpdate(pkg, pkgList); !update.name.isEmpty())
                updateBatch.append(std::move(update));
        }
    }

    if (!installBatch.isEmpty())
        emit packageActionRequested(installBatch, ActionType::Install);
    if (!updateBatch.isEmpty())
        emit packageActionRequested(updateBatch, ActionType::Update);
    if (!reinstallBatch.isEmpty())
        emit packageActionRequested(reinstallBatch, ActionType::Reinstall);
    if (!rollbackBatch.isEmpty())
        emit packageActionRequested(rollbackBatch, ActionType::Rollback);
    if (!removeBatch.isEmpty())
        emit packageActionRequested(removeBatch, ActionType::Remove);
    if (!unselectBatch.isEmpty())
        emit packageUnselectRequested(unselectBatch);
    if (!lockBatch.isEmpty())
        emit packageActionRequested(lockBatch, ActionType::Lock);
    if (!unlockBatch.isEmpty())
        emit packageActionRequested(unlockBatch, ActionType::Unlock);
    if (!priorityBatch.isEmpty())
        emit packageActionRequested(priorityBatch, ActionType::Prioritize);
    if (!deprioritizeBatch.isEmpty())
        emit packageActionRequested(deprioritizeBatch, ActionType::Deprioritize);
}

/**
 * @brief Handles Build, Update Build, Rebuild, Remove, and Unselect on SlackBuild rows,
 *        resolving SlackBuild dependencies recursively in bottom-up compilation order.
 * @param cmd SlackBuild action requested by shortcut or context menu.
 */
void RepositoryTab::executeSlackBuildCommand(const ActionType cmd) {
    const QModelIndexList selectedProxyIndexes = packageTable->selectionModel()->selectedRows();
    if (selectedProxyIndexes.isEmpty())
        return;

    QSet<int> selectedSourceRows;
    selectedSourceRows.reserve(selectedProxyIndexes.size());
    for (const QModelIndex &proxyIdx: selectedProxyIndexes)
        selectedSourceRows.insert(proxyModel->mapToSource(proxyIdx).row());

    const QString currentRepoContext = this->property("repoName").toString();

    QList<PendingPkg> buildBatch, updateBuildBatch, rebuildBatch, removeBatch, unselectBatch;
    QSet<QString> addedToBuild, visiting;

    for (const int row: selectedSourceRows) {
        if (row < 0 || row >= packageModel->rowCount())
            continue;

        const auto &rowData = packageModel->rowAt(row);
        if (!rowData.isSlackBuild)
            continue;

        const QString &name = rowData.name;
        const QString &ver = rowData.version;
        const QString repo = !rowData.repoName.isEmpty() ? rowData.repoName : currentRepoContext;

        if (cmd == ActionType::Unselect) {
            if (rowData.pendingStatus == PkgStatus::Reset)
                continue;

            PendingPkg pending;
            pending.name = name;
            pending.version = !rowData.targetVersion.isEmpty() ? rowData.targetVersion : ver;
            pending.repoName = !rowData.targetRepo.isEmpty() ? rowData.targetRepo : repo;
            pending.isSlackBuild = true;
            unselectBatch.append(std::move(pending));
            continue;
        }

        if (rowData.status == PkgStatus::Excluded)
            continue;

        if (cmd == ActionType::Remove) {
            if (!rowData.isInstalled)
                continue;

            PendingPkg pending;
            pending.name = name;
            pending.version = ver;
            pending.repoName = repo;
            pending.isSlackBuild = true;
            removeBatch.append(std::move(pending));
            continue;
        }

        const SlackBuildInfo sb = packagesManager->getSlackBuildInfo(repo, name, ver);
        if (sb.name.isEmpty())
            continue;

        if (cmd == ActionType::Build) {
            if (rowData.isInstalled)
                continue;

            addBuildWithDependencies(sb.name, sb.version, repo, addedToBuild, visiting, buildBatch);
            continue;
        }

        if (cmd == ActionType::UpdateBuild) {
            if (!rowData.isInstalled)
                continue;

            if (SlackBuilds::extractUpstreamVersion(sb.installedVersion) == sb.version)
                continue;

            if (!sb.required.trimmed().isEmpty()) {
                for (const QString &rawDep: sb.required.split(u' ', Qt::SkipEmptyParts)) {
                    const QString depName = rawDep.trimmed();
                    if (depName.isEmpty() || depName.startsWith(u'%') ||
                        addedToBuild.contains(depName) || visiting.contains(depName)) {
                        continue;
                    }

                    if (packagesManager->getInstalledNames().contains(depName))
                        continue;

                    const SlackBuildInfo depSb = findSlackBuildDependencyCandidate(depName, repo);
                    if (depSb.name.isEmpty() || depSb.isInstalled)
                        continue;

                    addBuildWithDependencies(depSb.name, depSb.version, depSb.repoName,
                                             addedToBuild, visiting, buildBatch, sb.name);
                }
            }

            addedToBuild.insert(sb.name);
            PendingPkg pending = createPendingSlackBuild(sb, repo);
            pending.previousVersion = sb.installedVersion;
            updateBuildBatch.append(std::move(pending));
            continue;
        }

        if (cmd == ActionType::Rebuild) {
            if (!rowData.isInstalled)
                continue;

            rebuildBatch.append(createPendingSlackBuild(sb, repo));
        }
    }

    if (!buildBatch.isEmpty())
        emit packageActionRequested(buildBatch, ActionType::Build);
    if (!updateBuildBatch.isEmpty())
        emit packageActionRequested(updateBuildBatch, ActionType::UpdateBuild);
    if (!rebuildBatch.isEmpty())
        emit packageActionRequested(rebuildBatch, ActionType::Rebuild);
    if (!removeBatch.isEmpty())
        emit packageActionRequested(removeBatch, ActionType::Remove);
    if (!unselectBatch.isEmpty())
        emit packageUnselectRequested(unselectBatch);
}

/**
 * @brief Applies a status to many packages using a single view lock/unlock cycle.
 * @param pkgs The batch of packages to update.
 * @param st The pending action state (empty restores the default installed/available state).
 */
void RepositoryTab::updatePackageStatusBatch(const QList<PendingPkg> &pkgs, const PkgStatus st) const {
    if (pkgs.isEmpty())
        return;

    const bool isUpdateRelated = st == PkgStatus::Reset || st == PkgStatus::PendingUpdate ||
                                 st == PkgStatus::PendingRollback;
    packageTable->block();

    for (const auto &pkg: pkgs) {
        for (const auto candidateRows = nameRowIndex.values(pkg.name); const int row: candidateRows) {
            if (row < 0 || row >= packageModel->rowCount())
                continue;

            auto &rowData = packageModel->rowAt(row);
            if (rowData.name != pkg.name || rowData.isSlackBuild != pkg.isSlackBuild)
                continue;

            bool belongsToThisRow = false;
            if (rowData.isSlackBuild) {
                belongsToThisRow = (rowData.repoName == pkg.repoName);
            } else {
                const auto &pkgsInfo = rowData.pkgList;
                belongsToThisRow = pkgsInfo.isEmpty();
                for (const auto *p: pkgsInfo) {
                    if (p->repoName == pkg.repoName) {
                        belongsToThisRow = true;
                        break;
                    }
                }

                if (!belongsToThisRow && isUpdateRelated && SlackUtils::isHierarchyRepo(pkg.repoName)) {
                    if (SlackUtils::isHierarchyRepo(rowData.repoName)) {
                        belongsToThisRow = true;
                    } else {
                        for (const auto *p: pkgsInfo) {
                            if (SlackUtils::isHierarchyRepo(p->repoName)) {
                                belongsToThisRow = true;
                                break;
                            }
                        }
                    }
                }
            }

            if (!belongsToThisRow)
                continue;

            if (st == PkgStatus::Reset) {
                rowData.pendingStatus = PkgStatus::Reset;
                rowData.targetVersion.clear();
                rowData.targetRepo.clear();
                rowData.status = rowData.isInstalled ? PkgStatus::Installed : PkgStatus::Available;
            } else {
                rowData.pendingStatus = st;
                rowData.targetVersion = pkg.version;
                rowData.targetRepo = pkg.repoName;
                rowData.status = st;
            }
            packageModel->notifyRowChanged(row);
        }
    }

    packageTable->ublock();
}

/**
 * @brief Re-evaluates exception and priority rules across all loaded binary rows in place.
 */
void RepositoryTab::refreshTable() const {
    auto statusOf = [&](const QString &name, const QString &ver, const QString &repo) -> RuleSt {
        return ruleStatuses.value({name, ver, repo}, RuleSt::Normal);
    };

    const int count = packageModel->rowCount();
    packageTable->block();

    const QSet<QString> *instNames = packagesManager ? &packagesManager->getInstalledNames() : nullptr;

    for (int row = 0; row < count; ++row) {
        auto &r = packageModel->rowAt(row);

        if (r.isSlackBuild) {
            const RuleSt dStatus = statusOf(r.name, r.version, r.repoName);
            const bool isExcluded = dStatus == RuleSt::Excluded;

            if (r.pendingStatus == PkgStatus::Reset) {
                r.status = isExcluded
                               ? PkgStatus::Excluded
                               : r.isInstalled
                                     ? PkgStatus::Installed
                                     : PkgStatus::Available;
            } else if (isExcluded) {
                r.status = PkgStatus::Excluded;
            }

            r.isPrioritized = dStatus == RuleSt::Prioritized;
            packageModel->notifyRowChanged(row);
            continue;
        }

        bool rowHasPriorityWinner = false;

        for (const auto *pkg: r.pkgList) {
            if (statusOf(pkg->name, pkg->version, pkg->repoName) == RuleSt::Prioritized) {
                rowHasPriorityWinner = true;
                break;
            }
        }

        const RuleSt dStatus = statusOf(r.name, r.version, r.repoName);
        const bool isExcluded = dStatus == RuleSt::Excluded;

        if (r.pendingStatus == PkgStatus::Reset) {
            r.status = isExcluded ? PkgStatus::Excluded : r.isInstalled ? PkgStatus::Installed : PkgStatus::Available;
        } else if (isExcluded) {
            r.status = PkgStatus::Excluded;
        }

        r.isPrioritized = rowHasPriorityWinner;
        r.hasUpdate = !isExcluded && RepositoryTabUtils::computeHasUpdate(r.pkgList, globalByName, instNames);
        packageModel->notifyRowChanged(row);
    }

    packageTable->ublock();
}

/**
 * @brief Searches for a package that satisfies a specific dependency requirement.
 * @param depName The name of the dependency package to find.
 * @param parentRepoName The name of the repository associated with the parent package.
 * @return A PkgInfo object containing the package details if found, or an empty PkgInfo object otherwise.
 */
PkgInfo RepositoryTab::findDependencyCandidate(const QString &depName, const QString &parentRepoName) const {
    if (globalByName) {
        if (const auto it = globalByName->find(depName); it != globalByName->end()) {
            const QList<const PkgInfo *> &candidates = it.value();

            for (const auto *pkg: candidates) {
                if (pkg->isInstalled)
                    return *pkg;
            }

            for (const auto *pkg: candidates) {
                if (pkg->repoName == parentRepoName)
                    return *pkg;
            }
        }
    } else {
        if (packagesManager->getInstalledNames().contains(depName)) {
            for (const auto &repoData: packagesManager->getAvailablePackages()) {
                for (const auto &pkg: repoData.packages) {
                    if (pkg.name == depName && pkg.isInstalled) return pkg;
                }
            }
            for (const auto &pkg: packagesManager->getOrphanPackages()) {
                if (pkg.name == depName) return pkg;
            }
        }

        const auto &available = packagesManager->getAvailablePackages();
        if (const auto it = available.find(parentRepoName); it != available.end()) {
            for (const auto &pkg: it.value().packages) {
                if (pkg.name == depName)
                    return pkg;
            }
        }
    }

    return PkgInfo{};
}

/**
 * @brief Searches SlackBuild repositories for a dependency matching @p depName.
 *        Prioritizes @p parentRepoName, then SLACKBUILD_OFFICIAL, then other active SlackBuild repositories.
 * @param depName Name of the required SlackBuild dependency.
 * @param parentRepoName Repository hosting the parent SlackBuild.
 * @return Matching SlackBuildInfo entry, or empty if not found.
 */
SlackBuildInfo RepositoryTab::findSlackBuildDependencyCandidate(const QString &depName,
                                                                const QString &parentRepoName) const {
    const auto &sbRepos = packagesManager->getAvailableSlackBuilds();

    auto isAllowed = [&](const SlackBuildInfo &sb) {
        const QString ver = (sb.isInstalled && !sb.installedVersion.isEmpty()) ? sb.installedVersion : sb.version;
        return ruleStatuses.value({sb.name, ver, sb.repoName}, RuleSt::Normal) != RuleSt::Excluded;
    };

    auto isPrioritized = [&](const SlackBuildInfo &sb) {
        const QString ver = (sb.isInstalled && !sb.installedVersion.isEmpty()) ? sb.installedVersion : sb.version;
        return ruleStatuses.value({sb.name, ver, sb.repoName}, RuleSt::Normal) == RuleSt::Prioritized;
    };

    SlackBuildInfo fallback;
    auto checkRepo = [&](const QString &repoKey, SlackBuildInfo &outExact) -> bool {
        if (const auto it = sbRepos.constFind(repoKey); it != sbRepos.constEnd()) {
            for (const auto &sb: it.value().slackBuilds) {
                if (sb.name != depName || !isAllowed(sb))
                    continue;
                if (isPrioritized(sb)) {
                    outExact = sb;
                    return true;
                }
                if (fallback.name.isEmpty())
                    fallback = sb;
            }
        }
        return false;
    };

    SlackBuildInfo prioritizedMatch;
    if (checkRepo(parentRepoName, prioritizedMatch))
        return prioritizedMatch;

    if (parentRepoName != SLACKBUILD_OFFICIAL && checkRepo(SLACKBUILD_OFFICIAL, prioritizedMatch))
        return prioritizedMatch;

    for (auto it = sbRepos.cbegin(); it != sbRepos.cend(); ++it) {
        if (it.key() == parentRepoName || it.key() == SLACKBUILD_OFFICIAL)
            continue;
        if (checkRepo(it.key(), prioritizedMatch))
            return prioritizedMatch;
    }

    return fallback;
}

/**
 * @brief Recursively schedules a package and all its unresolved dependencies for installation.
 * @param pkgName The name of the package to be installed.
 * @param version The version of the package.
 * @param repoName The repository where the package is located.
 * @param addedToInstall A set tracking packages already processed to prevent duplicate processing or infinite loops.
 * @param installBatch The output list where scheduled pending packages are appended.
 * @param parentName The name of the package that triggered this dependency resolution (empty for the root package).
 */
void RepositoryTab::addInstallWithDependencies(const QString &pkgName, const QString &version,
                                               const QString &repoName, QSet<QString> &addedToInstall,
                                               QList<PendingPkg> &installBatch, const QString &parentName) const {
    if (addedToInstall.contains(pkgName))
        return;

    addedToInstall.insert(pkgName);

    PendingPkg pending = createPendingPackage(pkgName, version, repoName);
    pending.dependencyOf = parentName;
    installBatch.append(std::move(pending));

    auto info = packagesManager->getPackageInfo(repoName, pkgName, version);
    if (info.name.isEmpty())
        info = packagesManager->getPackageInfo({}, pkgName, version);

    if (!info.required.trimmed().isEmpty()) {
        for (const QString &rawDep: info.required.split(u',', Qt::SkipEmptyParts)) {
            QString depName = rawDep.trimmed();
            if (const int spaceIdx = static_cast<int>(depName.indexOf(QLatin1Char(' '))); spaceIdx != -1)
                depName = depName.left(spaceIdx).trimmed();

            if (depName.isEmpty() || addedToInstall.contains(depName))
                continue;

            const PkgInfo depCandidate = findDependencyCandidate(depName, repoName);
            if (depCandidate.name.isEmpty() || depCandidate.isInstalled)
                continue;

            addInstallWithDependencies(depCandidate.name, depCandidate.version, depCandidate.repoName,
                                       addedToInstall, installBatch, pkgName);
        }
    }
}

/**
 * @brief Recursively schedules uninstalled SlackBuild dependencies in bottom-up compilation order (post-order),
 *        so the deepest dependencies are appended before the packages that require them.
 * @param sbName Name of the SlackBuild to schedule.
 * @param version SlackBuild repository version.
 * @param repoName Repository hosting the SlackBuild.
 * @param addedToBuild Set tracking SlackBuild names already appended to avoid duplicates.
 * @param visiting Set tracking the active DFS path to prevent cycles.
 * @param buildBatch Output list receiving queued PendingPkg entries in compilation order.
 * @param parentName Parent SlackBuild name that required this dependency (empty for root selection).
 */
void RepositoryTab::addBuildWithDependencies(const QString &sbName, const QString &version,
                                             const QString &repoName, QSet<QString> &addedToBuild,
                                             QSet<QString> &visiting, QList<PendingPkg> &buildBatch,
                                             const QString &parentName) const {
    if (addedToBuild.contains(sbName) || visiting.contains(sbName))
        return;

    const SlackBuildInfo sb = packagesManager->getSlackBuildInfo(repoName, sbName, version);
    if (sb.name.isEmpty())
        return;

    visiting.insert(sbName);

    if (!sb.required.trimmed().isEmpty()) {
        for (const QString &rawDep: sb.required.split(u' ', Qt::SkipEmptyParts)) {
            const QString depName = rawDep.trimmed();
            if (depName.isEmpty() || depName.startsWith(u'%') ||
                addedToBuild.contains(depName) || visiting.contains(depName)) {
                continue;
            }

            if (packagesManager->getInstalledNames().contains(depName))
                continue;

            const SlackBuildInfo depSb = findSlackBuildDependencyCandidate(depName, repoName);
            if (depSb.name.isEmpty() || depSb.isInstalled)
                continue;

            addBuildWithDependencies(depSb.name, depSb.version, depSb.repoName,
                                     addedToBuild, visiting, buildBatch, sbName);
        }
    }

    visiting.remove(sbName);
    addedToBuild.insert(sbName);

    PendingPkg pending = createPendingSlackBuild(sb, repoName);
    pending.dependencyOf = parentName;
    buildBatch.append(std::move(pending));
}

/**
 * @brief Looks up an exact package exception rule matching the target package and repository scope.
 *        Accepts menu-created (^pkg$) and manual literal (pkg) rules across the target repo,
 *        Official Repos (for official packages), specific official branches, or Any Repository (Multiple).
 * @param pkg Base name of the package.
 * @param repo Repository name associated with the package row.
 * @param rules List of currently active rules loaded from configuration.
 * @return Matching RuleEntry if found, or an empty RuleEntry otherwise.
 */
RuleEntry RepositoryTab::findMenuLockRule(const QString &pkg, const QString &repo,
                                          const QList<RuleEntry> &rules) {
    const bool isOfficial = SlackUtils::isOfficialRepo(repo);
    const QString lockRepo = isOfficial ? OFFICIAL_REPOSITORIES : repo;

    for (const RuleEntry &r: rules) {
        if (r.type != EXCEPT || r.scope != BY_PKG)
            continue;

        if (!RuleEntry::matchesPackageExact(r.rule, pkg))
            continue;

        const bool repoMatches = r.repo == lockRepo || r.repo == ALL_REPOSITORIES || r.repo == repo ||
                                 (isOfficial && SlackUtils::isOfficialRepo(r.repo));
        if (repoMatches)
            return r;
    }

    return {};
}

/**
 * @brief Looks up an exact package priority rule matching the target package row.
 *        Accepts menu-created (^pkg$) and manual literal (pkg) rules, preferring the row's own
 *        repository and falling back to any other repository prioritizing the same package.
 * @param rowData Row snapshot from PackageTableModel.
 * @param fallbackRepo Tab-level repository name used if row repoName is empty.
 * @param rules List of currently active rules loaded from configuration.
 * @return Matching RuleEntry if found, or an empty RuleEntry otherwise.
 */
RuleEntry RepositoryTab::findMenuPriorityRule(const PackageRowData &rowData, const QString &fallbackRepo,
                                              const QList<RuleEntry> &rules) const {
    QStringList candidateRepos;
    const QString primaryRepo = !rowData.repoName.isEmpty() ? rowData.repoName : fallbackRepo;
    if (!primaryRepo.isEmpty())
        candidateRepos.append(primaryRepo);

    if (rowData.isPrioritized) {
        for (const auto *p: rowData.pkgList) {
            if (ruleStatuses.value({p->name, p->version, p->repoName}, RuleSt::Normal) == RuleSt::Prioritized &&
                !candidateRepos.contains(p->repoName)) {
                candidateRepos.append(p->repoName);
            }
        }
    }

    RuleEntry fallbackMatch;
    for (const RuleEntry &r: rules) {
        if (r.type != PRIORITY || r.scope != BY_PKG)
            continue;

        if (!RuleEntry::matchesPackageExact(r.rule, rowData.name))
            continue;

        if (candidateRepos.contains(r.repo))
            return r;

        if (fallbackMatch.rule.isEmpty())
            fallbackMatch = r;
    }

    return fallbackMatch;
}
