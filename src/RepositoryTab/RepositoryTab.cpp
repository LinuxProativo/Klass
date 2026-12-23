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

    if (!isSlackBuild) {
        const Icon::IconManager icon;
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

        removeAction = new QAction(icon.getIcon(Icon::Id::MarkRemove, COLOR_RED), tr("Remove"), this);
        removeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
        removeAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        packageTable->addAction(removeAction);
        connect(removeAction, &QAction::triggered, this, &RepositoryTab::onRemoveShortcut);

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

        unselectAct = new QAction(icon.getIcon(Icon::Id::Unselect, QPalette().color(QPalette::Dark)), tr("Unselect"),
                                  this);
        unselectAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
        unselectAct->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        packageTable->addAction(unselectAct);
        connect(unselectAct, &QAction::triggered, this, &RepositoryTab::onUnselectShortcut);
    }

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

    detailsTab = new QTabWidget();
    detailsTab->addTab(infoTextW, tr("Info"));
    detailsTab->addTab(filelistW, tr("Files"));
    detailsTab->setMinimumWidth(250);

    connect(detailsTab, &QTabWidget::currentChanged, this, [this](const int index) {
        if (index == 1) updateFileList();
    });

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

    fieldFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    depMidFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    depLastFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    descFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    boldFormat.setFontWeight(QFont::Bold);
    normalFormat.setFontWeight(QFont::Normal);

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
void RepositoryTab::onVersionChanged(const QModelIndex &pIndex, const int vIndex) {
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
        } else if (pendingStatus == PkgStatus::PendingUpdate &&
                   (nPkg->isInstalled || nPkg->version == rowData.targetVersion)) {
            packageState = PkgStatus::PendingUpdate;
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
        rowData.hasUpdate = RepositoryTabUtils::computeHasUpdate(rowData.pkgList,
                                                                 this->property("attachTesting").toBool());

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
 * @brief Lazily loads installed files into the TreeWidget file view.
 */
void RepositoryTab::updateFileList() {
    if (!selectedPkgInstalled || selectedPkgName.isEmpty()) {
        fileModel->setStringList({});
        detailsTab->setTabText(1, tr("Files"));
        activeFileSignature.clear();
        return;
    }

    const QString signature = selectedPkgName + u'-' + selectedPkgVersion;
    if (activeFileSignature == signature)
        return;

    activeFileSignature = signature;
    const QStringList files = Packages::listPackageFiles(selectedPkgName, selectedPkgVersion);
    fileModel->setStringList(files);
    detailsTab->setTabText(1, tr("Files") + QStringLiteral(" (%1)").arg(files.size()));
}

/**
 * @brief Displays detailed package or SlackBuild information when a row is selected in the table view.
 * @param selected Newly selected ranges.
 * @param deselected Unselected ranges.
 */
void RepositoryTab::onSelectionChanged(const QItemSelection &selected, const QItemSelection &deselected) {
    (void) deselected;
    if (selected.indexes().isEmpty()) return;

    const QModelIndex proxyIndex = selected.indexes().first();
    const QModelIndex sourceIndex = proxyModel->mapToSource(proxyIndex);
    const int row = sourceIndex.row();
    if (row < 0 || row >= packageModel->rowCount()) return;

    const auto &rowData = packageModel->rowAt(row);

    QString repoName = rowData.repoName;
    if (repoName.isEmpty())
        repoName = this->property("repoName").toString();
    Debug::msg("Active repository context", "RepositoryTab", {DColor::Violet, repoName});

    if (repoName == SLACK_OTHERS)
        repoName.clear();

    const QString name = rowData.name;
    const QString version = rowData.version;
    const bool isInstalled = rowData.isInstalled;

    if (isSlackBuild) {
        const SlackBuildInfo sb = packagesManager->getSlackBuildInfo(repoName, name, version);
        const QString mirrorUrl = mirrorMap.value(repoName, QString{});

        infoText->clear();
        const QFontMetrics metrics(infoText->font());
        int maxLabelWidth = 0;

        const QStringList labels = {
            tr("SlackBuild Name") + ":",
            tr("SlackBuild Version") + ":",
            tr("Installed Version") + ":",
            tr("SlackBuild Repository") + ":",
            tr("Mirror URL") + ":",
            tr("SlackBuild Location") + ":",
            tr("SlackBuild Files") + ":",
            tr("Download") + ":",
            tr("Download (x86_64)") + ":",
            tr("MD5SUM") + ":",
            tr("MD5SUM (x86_64)") + ":",
            tr("Requires") + ":"
        };

        for (const QString &label: labels) {
            if (const int width = metrics.horizontalAdvance(label); width > maxLabelWidth)
                maxLabelWidth = width;
        }

        const int tabPosition = maxLabelWidth + 20;
        QList<QTextOption::Tab> tabs;
        tabs.append(QTextOption::Tab(tabPosition, QTextOption::LeftTab));

        fieldFormat.setTabPositions(tabs);
        depMidFormat.setLeftMargin(tabPosition);
        depLastFormat.setLeftMargin(tabPosition);

        QTextCursor cursor(infoText->textCursor());
        cursor.setBlockFormat(fieldFormat);

        auto formatSpaceSeparated = [](const QString &raw) {
            return raw.split(u' ', Qt::SkipEmptyParts).join(u',');
        };

        appendField(cursor, labels.at(0), name);
        appendField(cursor, labels.at(1), sb.version);
        appendField(cursor, labels.at(2), sb.isInstalled ? sb.installedVersion : QString{});
        appendField(cursor, labels.at(3), repoName);
        appendField(cursor, labels.at(4), mirrorUrl);
        appendField(cursor, labels.at(5), sb.location);
        appendField(cursor, labels.at(6), sb.files);
        appendDependencyField(cursor, labels.at(7), formatSpaceSeparated(sb.download));
        appendDependencyField(cursor, labels.at(8), formatSpaceSeparated(sb.downloadX86_64));
        appendDependencyField(cursor, labels.at(9), formatSpaceSeparated(sb.md5sum));
        appendDependencyField(cursor, labels.at(10), formatSpaceSeparated(sb.md5sumX86_64));
        appendDependencyField(cursor, labels.at(11), formatSpaceSeparated(sb.required));

        if (!sb.shortDesc.trimmed().isEmpty()) {
            if (!infoText->document()->isEmpty()) {
                cursor.insertBlock();
                cursor.setBlockFormat(fieldFormat);
            }

            cursor.setCharFormat(boldFormat);
            cursor.insertText(tr("Short Description") + ":");
            cursor.setBlockFormat(descFormat);
            cursor.insertText(QString(QChar::LineSeparator));
            cursor.setCharFormat(normalFormat);
            cursor.insertText(sb.shortDesc.trimmed());
        }

        selectedPkgName = name;
        selectedPkgVersion = !sb.installedVersion.isEmpty() ? sb.installedVersion : version;
        selectedPkgInstalled = isInstalled;

        if (activeFileSignature != (selectedPkgName + u'-' + selectedPkgVersion))
            activeFileSignature.clear();

        if (detailsTab->currentIndex() == 1) {
            updateFileList();
        } else {
            fileModel->setStringList({});
            detailsTab->setTabText(1, tr("Files"));
        }
        return;
    }

    auto info = packagesManager->getPackageInfo(repoName, name, version);
    Debug::msg("Selected package target", "RepositoryTab", {DColor::Cyan, QString("%1-%2").arg(name, version)});

    if (info.name.isEmpty() && isInstalled && !repoName.isEmpty())
        info = packagesManager->getPackageInfo({}, name, version);

    const QString detailedDesc = info.detailedDesc;
    const QString comp = info.compressedSize;
    const QString uncomp = info.uncompressedSize;
    const QString required = info.required;
    const QString conflicts = info.conflicts;
    const QString suggests = info.suggests;
    const QString mirrorUrl = mirrorMap.value(repoName, QString{});
    const ChecksumEntry pkgEntry = packagesManager->getChecksumEntry(repoName, name, version, FileFormat::Package);
    const ChecksumEntry ascEntry = packagesManager->getChecksumEntry(repoName, name, version, FileFormat::Asc);

    infoText->clear();
    const QFontMetrics metrics(infoText->font());
    int maxLabelWidth = 0;

    const QStringList labels = {
        tr("Package Name") + ":",
        tr("Package Version") + ":",
        tr("Package Repository") + ":",
        tr("Mirror URL") + ":",
        tr("Package Size") + ":",
        tr("Installed Package Size") + ":",
        tr("Package MD5") + ":",
        tr("Signature MD5") + ":",
        tr("Repository Path") + ":",
        tr("Package Required") + ":",
        tr("Package Conflicts") + ":",
        tr("Package Suggests") + ":"
    };

    for (const QString &label: labels) {
        if (const int width = metrics.horizontalAdvance(label); width > maxLabelWidth)
            maxLabelWidth = width;
    }

    const int tabPosition = maxLabelWidth + 20;
    QList<QTextOption::Tab> tabs;
    tabs.append(QTextOption::Tab(tabPosition, QTextOption::LeftTab));

    fieldFormat.setTabPositions(tabs);
    depMidFormat.setLeftMargin(tabPosition);
    depLastFormat.setLeftMargin(tabPosition);

    QTextCursor cursor(infoText->textCursor());
    cursor.setBlockFormat(fieldFormat);

    appendField(cursor, labels.at(0), name);
    appendField(cursor, labels.at(1), version);
    appendField(cursor, labels.at(2), repoName);
    appendField(cursor, labels.at(3), mirrorUrl);
    appendField(cursor, labels.at(4), comp);
    appendField(cursor, labels.at(5), uncomp);
    appendField(cursor, labels.at(6), pkgEntry.md5);
    appendField(cursor, labels.at(7), ascEntry.md5);
    appendField(cursor, labels.at(8), pkgEntry.relativePath);
    appendDependencyField(cursor, labels.at(9), required);
    appendDependencyField(cursor, labels.at(10), conflicts);
    appendDependencyField(cursor, labels.at(11), suggests);

    if (!detailedDesc.trimmed().isEmpty()) {
        if (!infoText->document()->isEmpty()) {
            cursor.insertBlock();
            cursor.setBlockFormat(fieldFormat);
        }

        cursor.setCharFormat(boldFormat);
        cursor.insertText(tr("Package Description") + ":");
        cursor.setBlockFormat(descFormat);
        cursor.insertText(QString(QChar::LineSeparator));
        cursor.setCharFormat(normalFormat);

        QString flatDesc = detailedDesc;
        flatDesc.replace(QStringLiteral("\r\n"), QString(QChar::LineSeparator));
        flatDesc.replace(QStringLiteral("\n"), QString(QChar::LineSeparator));
        cursor.insertText(flatDesc);
    }

    selectedPkgName = name;
    selectedPkgVersion = version;
    selectedPkgInstalled = isInstalled;

    if (activeFileSignature != (name + u'-' + version))
        activeFileSignature.clear();

    if (detailsTab->currentIndex() == 1) {
        updateFileList();
    } else {
        fileModel->setStringList({});
        detailsTab->setTabText(1, tr("Files"));
    }
}

/**
 * @brief Appends a single "label \t value" field as a new block in the info panel.
 * @param cursor Cursor positioned at the end of infoText's document; advanced past the inserted block.
 * @param label Bold field name shown before the tab stop (e.g. "Package Name:").
 * @param value Plain-text value shown after the tab stop; the field is skipped when this is blank.
 */
void RepositoryTab::appendField(QTextCursor cursor, const QString &label, const QString &value) const {
    if (value.trimmed().isEmpty()) return;

    if (!infoText->document()->isEmpty()) {
        cursor.insertBlock();
        cursor.setBlockFormat(fieldFormat);
    }

    cursor.setCharFormat(boldFormat);
    cursor.insertText(label);
    cursor.setCharFormat(normalFormat);
    cursor.insertText(QStringLiteral("\t") + value);
}

/**
 * @brief Appends a label followed by a comma-separated dependency list.
 * @param cursor Cursor positioned at the end of infoText's document; advanced past the inserted blocks.
 * @param label Bold field name shown before the first dependency (e.g. "Package Required:").
 * @param value Comma-separated list of dependency names; the field is skipped when this is blank.
 */
void RepositoryTab::appendDependencyField(QTextCursor cursor, const QString &label, const QString &value) const {
    if (value.trimmed().isEmpty()) return;
    if (!infoText->document()->isEmpty())
        cursor.insertBlock();

    cursor.setBlockFormat(fieldFormat);
    cursor.setCharFormat(boldFormat);
    cursor.insertText(label);

    const QStringList depList = value.split(u',', Qt::SkipEmptyParts);
    cursor.setCharFormat(normalFormat);
    cursor.insertText(QStringLiteral("\t") + depList.at(0).trimmed());

    if (depList.size() == 1) {
        cursor.setBlockFormat(fieldFormat);
    } else {
        QTextBlockFormat firstDepFormat = fieldFormat;
        firstDepFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
        cursor.setBlockFormat(firstDepFormat);
    }

    for (int i = 1; i < depList.size(); ++i) {
        cursor.insertBlock();

        if (i == depList.size() - 1)
            cursor.setBlockFormat(depLastFormat);
        else
            cursor.setBlockFormat(depMidFormat);

        cursor.setCharFormat(normalFormat);
        cursor.insertText(depList.at(i).trimmed());
    }
}

/**
 * @brief Thread-safe helper that groups packages and constructs sorted table rows off the GUI thread.
 * @param pkgs List of package pointers belonging to the target repository tab.
 * @param repoContext Repository context name (or ALL_REPOSITORIES).
 * @param attachTestingEnabled Whether testing branch is attached to official.
 * @param ruleStatuses Pre-resolved rule statuses map.
 * @param outSortedCategories Optional output list receiving sorted category names.
 * @return Pre-sorted list of PackageRowData ready for model swap.
 */
QList<PackageRowData> RepositoryTab::buildTableRows(const QList<const PkgInfo *> &pkgs,
                                                    const QString &repoContext,
                                                    const bool attachTestingEnabled,
                                                    const QHash<PkgKey, RuleSt> &ruleStatuses,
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
        row.hasUpdate = RepositoryTabUtils::computeHasUpdate(row.pkgList, attachTestingEnabled);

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
 * @param outSortedCategories Optional output list receiving sorted category names.
 * @return Pre-sorted list of PackageRowData ready for model swap.
 */
QList<PackageRowData> RepositoryTab::buildSlackBuildTableRows(const QList<SlackBuildInfo> &slackBuilds,
                                                              QStringList *outSortedCategories) {
    QSet<QString> categories;
    QList<PackageRowData> rows;
    rows.reserve(slackBuilds.size());

    for (const auto &sb: slackBuilds) {
        PackageRowData row;
        row.status = sb.isInstalled ? PkgStatus::Installed : PkgStatus::Available;
        row.isPrioritized = false;
        row.name = sb.name;
        row.version = sb.isInstalled && !sb.installedVersion.isEmpty() ? sb.installedVersion : sb.version;
        row.description = sb.description;
        row.category = sb.category;
        row.repoName = sb.repoName;
        row.isInstalled = sb.isInstalled;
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
 * @brief Determines the priority ranking for choosing an update or install target repository.
 * @param repo Name or path of the repository to evaluate.
 * @param rowIsTestingOnly Flag indicating if the current row context is restricted exclusively to testing repositories.
 * @return Integer score (0–3) representing repository precedence (higher score indicates higher priority).
 */
int RepositoryTab::getRepoPriority(const QString &repo, const bool rowIsTestingOnly) const {
    return RepositoryTabUtils::repoPriority(repo, this->property("attachTesting").toBool(), rowIsTestingOnly);
}

/**
 * @brief Resolves candidate package records for installation or upgrade evaluation.
 * @param pkg Name of the target package to resolve.
 * @param fallback List of fallback package pointers used when primary resolution yields no match.
 * @param testing Flag indicating whether testing repository candidates should be considered.
 * @return List of candidate PkgInfo pointers prioritized for installation or update.
 */
QList<const PkgInfo *> RepositoryTab::resolveCand(const QString &pkg, const QList<const PkgInfo *> &fallback,
                                                  const bool testing) const {
    bool rowIsHierarchy = false;
    for (const auto *pkgPtr: fallback) {
        if (SlackUtils::isHierarchyRepo(pkgPtr->repoName)) {
            rowIsHierarchy = true;
            break;
        }
    }

    if (!rowIsHierarchy)
        return fallback;

    if (!globalByName)
        return fallback;

    const auto it = globalByName->find(pkg);
    if (it == globalByName->end())
        return fallback;

    const QList<const PkgInfo *> &global = it.value();

    QList<const PkgInfo *> hierarchyOnly;
    hierarchyOnly.reserve(global.size());
    for (const auto *pkgPtr: global) {
        if (SlackUtils::isHierarchyRepo(pkgPtr->repoName))
            hierarchyOnly.append(pkgPtr);
    }

    if (this->property("attachTesting").toBool() || testing)
        return hierarchyOnly;

    QList<const PkgInfo *> filtered;
    filtered.reserve(hierarchyOnly.size());
    for (const auto *pkgPtr: hierarchyOnly) {
        if (!SlackUtils::isTestingRepo(pkgPtr->repoName))
            filtered.append(pkgPtr);
    }
    return filtered;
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
 * @brief Resolves the best available update candidate for a given package among repository entries.
 * @param pkg Name of the package to resolve.
 * @param list List of candidate PkgInfo pointers associated with the package.
 * @param testing Flag indicating whether testing repository candidates are eligible.
 * @return PendingPkg structure representing the optimal update target.
 */
PendingPkg RepositoryTab::resolveBestUpdate(const QString &pkg, const QList<const PkgInfo *> &list,
                                            const bool testing) const {
    const bool rowIsTestingOnly = RepositoryTabUtils::isTestingOnly(list);

    if (rowIsTestingOnly && !testing && !this->property("attachTesting").toBool())
        return PendingPkg{};

    const QList<const PkgInfo *> candidates = resolveCand(pkg, list, rowIsTestingOnly);

    const PkgInfo *installedCandidate = nullptr;
    for (const auto *pkgPtr: candidates) {
        if (pkgPtr->isInstalled) {
            installedCandidate = pkgPtr;
            break;
        }
    }

    if (!installedCandidate && SlackUtils::isOfficialBase(this->property("repoName").toString())) {
        if (globalByName) {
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
    }

    if (!installedCandidate ||
        ruleStatuses.value({installedCandidate->name, installedCandidate->version, installedCandidate->repoName},
                           RuleSt::Normal) == RuleSt::Excluded) {
        return PendingPkg{};
    }

    const PkgInfo *bestCand = nullptr;
    int maxPriority = -1;

    for (const auto *p: candidates) {
        if (p->isInstalled || ruleStatuses.value({p->name, p->version, p->repoName},
                                                 RuleSt::Normal) == RuleSt::Excluded)
            continue;

        if (const int priority = getRepoPriority(p->repoName, rowIsTestingOnly); priority > maxPriority) {
            maxPriority = priority;
            bestCand = p;
        }
    }

    if (bestCand) {
        const int installedPriority = getRepoPriority(installedCandidate->repoName, rowIsTestingOnly);
        const bool isHigherPriority = maxPriority > installedPriority;
        const bool isSamePriorityNewVersion =
                maxPriority == installedPriority && bestCand->version != installedCandidate->version;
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
 * @brief Scans every row currently in this tab and resolves an available update, if any, for each.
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
        if (rowData.status == PkgStatus::Excluded || rowData.pkgList.isEmpty())
            continue;

        if (PendingPkg update = resolveBestUpdate(rowData.name, rowData.pkgList, false); !update.name.isEmpty())
            updates.append(std::move(update));
    }

    return updates;
}

/**
 * @brief Lists every package available in the official hierarchy (Slackware/Patches always, Testing only if merged).
 * @return List of PendingPkg entries representing not-yet-installed official packages.
 */
QList<PendingPkg> RepositoryTab::collectNewInstalls() const {
    QList<PendingPkg> installs;
    if (isSlackBuild || !globalByName)
        return installs;

    const QSet<QString> &installedNames = packagesManager->getInstalledNames();
    const bool attachTestingEnabled = this->property("attachTesting").toBool();

    for (auto [pkgName, pkgList]: std::as_const(*globalByName).asKeyValueRange()) {
        if (installedNames.contains(pkgName))
            continue;

        const PkgInfo *bestCand = nullptr;
        int maxPriority = -1;

        for (const auto *pkg: pkgList) {
            if (pkg->isInstalled || !SlackUtils::isHierarchyRepo(pkg->repoName) ||
                (!attachTestingEnabled && SlackUtils::isTestingRepo(pkg->repoName)) ||
                ruleStatuses.value({pkg->name, pkg->version, pkg->repoName},
                                   RuleSt::Normal) == RuleSt::Excluded)
                continue;

            if (const int priority = getRepoPriority(pkg->repoName, false); priority > maxPriority) {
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
 * @brief Shows the context menu for the repository tab at the given position.
 * @param pos The local coordinates where the context menu should be displayed.
 */
void RepositoryTab::showContextMenu(const QPoint &pos) {
    if (isSlackBuild || packageTable->selectionModel()->selectedRows().isEmpty())
        return;

    ContextMenu menu(this);
    menu.addAction(installAction);
    menu.addAction(upgradeAction);
    menu.addAction(reinstallAction);
    // menu.addAction(rollbackAction); // TODO NO ACTIVE
    menu.addAction(removeAction);
    menu.addSeparator();
    ContextMenu *adminMenu = menu.addContextMenu(tr("Administrative Actions"));
    adminMenu->addAction(lockAction);
    adminMenu->addAction(priorityAct);
    menu.addSeparator();
    menu.addAction(unselectAct);
    menu.exec(packageTable->viewport()->mapToGlobal(pos));
}

/**
 * @brief Runs @p cmd against every currently-selected row and emits the resulting batches.
 * @param cmd Which action to run.
 */
void RepositoryTab::executeCommand(const ActionType cmd) {
    if (isSlackBuild)
        return;

    const QModelIndexList selectedProxyIndexes = packageTable->selectionModel()->selectedRows();
    if (selectedProxyIndexes.isEmpty())
        return;

    QSet<int> selectedSourceRows;
    selectedSourceRows.reserve(selectedProxyIndexes.size());

    for (const QModelIndex &proxyIdx: selectedProxyIndexes)
        selectedSourceRows.insert(proxyModel->mapToSource(proxyIdx).row());

    const QString currentRepoContext = this->property("repoName").toString();

    QList<PendingPkg> installBatch, updateBatch, reinstallBatch, removeBatch, unselectBatch;
    QList<PendingPkg> lockBatch, priorityBatch;
    QSet<QString> addedToInstall, addedRuleKeys;

    for (const int row: selectedSourceRows) {
        if (row < 0 || row >= packageModel->rowCount())
            continue;

        const auto &rowData = packageModel->rowAt(row);
        if (rowData.status == PkgStatus::Excluded)
            continue;

        const QString pkg = rowData.name;
        const QString ver = rowData.version;
        QString repo = rowData.repoName;
        if (repo.isEmpty())
            repo = currentRepoContext;

        if (cmd == ActionType::Lock) {
            if (rowData.pendingStatus != PkgStatus::Reset) {
                PendingPkg unselectPending;
                unselectPending.name = pkg;
                unselectPending.version = !rowData.targetVersion.isEmpty() ? rowData.targetVersion : ver;
                unselectPending.repoName = !rowData.targetRepo.isEmpty() ? rowData.targetRepo : repo;
                unselectBatch.append(std::move(unselectPending));
            }

            if (!addedRuleKeys.contains(pkg)) {
                addedRuleKeys.insert(pkg);
                PendingPkg lockPending;
                lockPending.name = pkg;
                lockPending.version = ver;
                lockPending.repoName = ALL_REPOSITORIES;
                lockPending.rulePattern = QStringLiteral("^%1$").arg(QRegularExpression::escape(pkg));
                lockBatch.append(std::move(lockPending));
            }
            continue;
        }

        if (cmd == ActionType::Prioritize) {
            if (repo.isEmpty() || repo == ALL_REPOSITORIES)
                continue;

            const QString key = pkg + u'|' + repo;
            if (!addedRuleKeys.contains(key)) {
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

        const bool isInstalled = rowData.isInstalled;
        const auto &pkgList = rowData.pkgList;
        const bool rowIsTestingOnly = RepositoryTabUtils::isTestingOnly(pkgList);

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

        if (cmd == ActionType::Install) {
            if (isInstalled) continue;

            const QList<const PkgInfo *> candidates = resolveCand(pkg, pkgList, rowIsTestingOnly);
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
                    if (const int priority = getRepoPriority(pkgPtr->repoName, rowIsTestingOnly);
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
            if (PendingPkg update = resolveBestUpdate(pkg, pkgList, true); !update.name.isEmpty())
                updateBatch.append(std::move(update));
        }
    }

    if (!installBatch.isEmpty())
        emit packageActionRequested(installBatch, ActionType::Install);
    if (!updateBatch.isEmpty())
        emit packageActionRequested(updateBatch, ActionType::Update);
    if (!reinstallBatch.isEmpty())
        emit packageActionRequested(reinstallBatch, ActionType::Reinstall);
    if (!removeBatch.isEmpty())
        emit packageActionRequested(removeBatch, ActionType::Remove);
    if (!unselectBatch.isEmpty())
        emit packageUnselectRequested(unselectBatch);
    if (!lockBatch.isEmpty())
        emit packageActionRequested(lockBatch, ActionType::Lock);
    if (!priorityBatch.isEmpty())
        emit packageActionRequested(priorityBatch, ActionType::Prioritize);
}

/**
 * @brief Applies a status to many packages using a single view lock/unlock cycle.
 * @param pkgs The batch of packages to update.
 * @param st The pending action state (empty restores the default installed/available state).
 */
void RepositoryTab::updatePackageStatusBatch(const QList<PendingPkg> &pkgs, const PkgStatus st) const {
    if (isSlackBuild || pkgs.isEmpty())
        return;

    const bool attachTestingEnabled = this->property("attachTesting").toBool();
    const bool isUpdateRelated = st == PkgStatus::Reset || st == PkgStatus::PendingUpdate;

    packageTable->block();

    for (const auto &pkg: pkgs) {
        for (const auto candidateRows = nameRowIndex.values(pkg.name); const int row: candidateRows) {
            if (row < 0 || row >= packageModel->rowCount())
                continue;

            auto &rowData = packageModel->rowAt(row);
            if (rowData.name != pkg.name)
                continue;

            const auto &pkgsInfo = rowData.pkgList;
            bool belongsToThisRow = pkgsInfo.isEmpty();
            for (const auto *p: pkgsInfo) {
                if (p->repoName == pkg.repoName) {
                    belongsToThisRow = true;
                    break;
                }
            }

            if (!belongsToThisRow && isUpdateRelated) {
                bool rowIsHierarchy = false;
                for (const auto *p: pkgsInfo) {
                    if (SlackUtils::isHierarchyRepo(p->repoName)) {
                        rowIsHierarchy = true;
                        break;
                    }
                }

                if (rowIsHierarchy) {
                    const bool rowIsTestingOnly = RepositoryTabUtils::isTestingOnly(pkgsInfo);
                    const bool pkgIsTesting = SlackUtils::isTestingRepo(pkg.repoName);
                    const bool pkgIsPatches = SlackUtils::isPatchesRepo(pkg.repoName);

                    if (attachTestingEnabled) {
                        if (pkgIsPatches || pkgIsTesting)
                            belongsToThisRow = true;
                    } else if (pkgIsTesting || (pkgIsPatches && !rowIsTestingOnly)) {
                        belongsToThisRow = true;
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

            packageModel->notifyStatusChanged(row);
        }
    }

    packageTable->ublock();
}

/**
 * @brief Re-evaluates exception and priority rules across all loaded rows in place.
 */
void RepositoryTab::refreshTable() const {
    if (isSlackBuild)
        return;

    auto statusOf = [&](const QString &name, const QString &ver, const QString &repo) -> RuleSt {
        return ruleStatuses.value({name, ver, repo}, RuleSt::Normal);
    };

    const int count = packageModel->rowCount();
    packageTable->block();

    for (int row = 0; row < count; ++row) {
        auto &r = packageModel->rowAt(row);
        bool rowHasPriorityWinner = false;

        for (const auto *pkg: r.pkgList) {
            if (statusOf(pkg->name, pkg->version, pkg->repoName) == RuleSt::Prioritized) {
                rowHasPriorityWinner = true;
                break;
            }
        }

        const RuleSt dStatus = statusOf(r.name, r.version, r.repoName);
        const bool isExcluded = (dStatus == RuleSt::Excluded);

        if (r.pendingStatus == PkgStatus::Reset) {
            r.status = isExcluded ? PkgStatus::Excluded : r.isInstalled ? PkgStatus::Installed : PkgStatus::Available;
        } else if (isExcluded) {
            r.status = PkgStatus::Excluded;
        }

        r.isPrioritized = rowHasPriorityWinner;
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
