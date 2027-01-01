/**
 * @file SummaryDialog.cpp
 * @brief Implementation of SummaryDialog using TreeWidget with QStandardItemModel and SlackBuild env options.
 */

#include <QMessageBox>

#include <SlackBuildEnvDialog.hpp>
#include <SummaryDialog.hpp>

/**
 * @brief Formats a PendingPkg into a human-readable display string, showing temporary SlackBuild env when set.
 * @param pkg The pending package to format.
 * @return Formatted label string.
 */
QString SummaryDialog::formatPackageLabel(const PendingPkg &pkg) {
    QString label = !pkg.previousVersion.isEmpty()
                        ? QStringLiteral("%1-%2 ⟶ %1-%3").arg(pkg.name, pkg.previousVersion, pkg.version)
                        : QStringLiteral("%1-%2").arg(pkg.name, pkg.version);

    if (pkg.isSlackBuild && !pkg.sbEnv.trimmed().isEmpty())
        label += QStringLiteral("  [%1]").arg(pkg.sbEnv.trimmed());

    return label;
}

/**
 * @brief Groups packages by repo name, preserving first-seen repo order.
 * @param pkgs The packages to group.
 * @return Ordered list of (repoName, packages) groups.
 */
QList<QPair<QString, QList<PendingPkg> > > SummaryDialog::groupByRepo(const QList<PendingPkg> &pkgs) {
    QList<QPair<QString, QList<PendingPkg> > > groups;
    QHash<QString, int> indexByRepo;

    for (const auto &pkg: pkgs) {
        const QString repo = pkg.repoName.isEmpty() ? QObject::tr("Unknown") : pkg.repoName;

        if (const auto it = indexByRepo.constFind(repo); it != indexByRepo.constEnd()) {
            groups[it.value()].second.append(pkg);
        } else {
            indexByRepo.insert(repo, static_cast<int>(groups.size()));
            groups.append({repo, {pkg}});
        }
    }

    return groups;
}

/**
 * @brief Sets up window modality, size behaviors, and builds the layout displaying categorized package transactions.
 * @param parent Pointer to the parent widget container.
 */
SummaryDialog::SummaryDialog(QWidget *parent) : Dialog(parent, Qt::ApplicationModal) {
    this->setWindowTitle(tr("Pending Package Changes Summary"));
    this->setAttribute(Qt::WA_DeleteOnClose, false);
    this->minimum();
    this->fixed();

    headerLabel = new QLabel(tr("The following package changes are ready to be processed:"), this);
    headerLabel->setWordWrap(true);

    summaryModel = new QStandardItemModel(this);
    summaryTree = new TreeWidget(this);
    summaryTree->setModel(summaryModel);
    summaryTree->setHeaderHidden(true);
    summaryTree->setAnimated(true);
    summaryTree->setEditTriggers(QAbstractItemView::NoEditTriggers);

    QFont font = this->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() + 0.5);

    totalStatsLabel = new QLabel(tr("Pending package changes") + QStringLiteral(": 0."), this);
    totalStatsLabel->setFont(font);

    btnBuildOptions = new QPushButton(tr("Build Options..."), this);
    btnBuildOptions->setVisible(false);
    connect(btnBuildOptions, &QPushButton::clicked, this, &SummaryDialog::onBuildOptionsClicked);

    cancelBtn = new QPushButton(tr("Cancel"), this);
    confirmBtn = new QPushButton(tr("Proceed"), this);
    confirmBtn->setDefault(true);

    buttonLayout = new QHBoxLayout();
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->setSpacing(6);
    buttonLayout->addWidget(btnBuildOptions);
    buttonLayout->addSpacing(15);
    buttonLayout->addWidget(cancelBtn);
    buttonLayout->addWidget(confirmBtn);

    bottomLayout = new QHBoxLayout();
    bottomLayout->setContentsMargins(0, 4, 0, 0);
    bottomLayout->addWidget(totalStatsLabel, 0, Qt::AlignVCenter);
    bottomLayout->addStretch();
    bottomLayout->addLayout(buttonLayout);

    mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(headerLabel);
    mainLayout->addWidget(summaryTree);
    mainLayout->addLayout(bottomLayout);

    connect(confirmBtn, &QPushButton::clicked, this, &SummaryDialog::onConfirmClicked);
    connect(cancelBtn, &QPushButton::clicked, this, &SummaryDialog::onCancelClicked);
}

/**
 * @brief Destructor releasing summary model items.
 */
SummaryDialog::~SummaryDialog() {
    if (summaryModel)
        summaryModel->clear();
}

/**
 * @brief Rebuilds the summary tree from the current pending binary and SlackBuild queues.
 * @param installs List of packages queued for installation (including dependencies).
 * @param updates List of packages queued for upgrade.
 * @param reinstalls List of packages queued for reinstallation.
 * @param rollbacks List of packages queued for rollback.
 * @param removes List of packages queued for removal.
 * @param builds List of SlackBuilds queued for compilation (including dependencies).
 * @param updateBuilds List of SlackBuilds queued for update compilation.
 * @param rebuilds List of SlackBuilds queued for rebuild.
 * @param initialGlobalSbEnv Initial effective global SlackBuild environment variables.
 */
void SummaryDialog::loadTransaction(const QList<PendingPkg> &installs, const QList<PendingPkg> &updates,
                                    const QList<PendingPkg> &reinstalls, const QList<PendingPkg> &rollbacks,
                                    const QList<PendingPkg> &removes, const QList<PendingPkg> &builds,
                                    const QList<PendingPkg> &updateBuilds, const QList<PendingPkg> &rebuilds,
                                    const QString &initialGlobalSbEnv) {
    m_installs = installs;
    m_updates = updates;
    m_reinstalls = reinstalls;
    m_rollbacks = rollbacks;
    m_removes = removes;
    m_builds = builds;
    m_updateBuilds = updateBuilds;
    m_rebuilds = rebuilds;
    m_tempGlobalSbEnv = initialGlobalSbEnv;
    m_globalSbEnvModified = false;

    rebuildTree();
}

/**
 * @brief Populates the tree model and updates total counts and the Build Options button visibility.
 */
void SummaryDialog::rebuildTree() {
    summaryModel->clear();

    const int installCount = addInstallGroup(tr("To Install"), m_installs);
    const int updateCount = addGroup(tr("To Upgrade"), m_updates);
    const int reinstallCount = addGroup(tr("To Reinstall"), m_reinstalls);
    const int rollbackCount = addGroup(tr("To Rollback"), m_rollbacks);
    const int buildCount = addInstallGroup(tr("To Build"), m_builds);
    const int updateBuildCount = addGroup(tr("To Update Build"), m_updateBuilds);
    const int rebuildCount = addGroup(tr("To Rebuild"), m_rebuilds);
    const int removeCount = addGroup(tr("To Remove"), m_removes);

    summaryTree->expandAll();

    const int sbTotal = buildCount + updateBuildCount + rebuildCount;
    btnBuildOptions->setVisible(sbTotal > 0);

    totalCount = installCount + updateCount + reinstallCount + rollbackCount + sbTotal + removeCount;
    totalStatsLabel->setText(tr("Pending package changes") + QStringLiteral(": %1.").arg(totalCount));
    confirmBtn->setEnabled(totalCount > 0);
}

/**
 * @brief Opens SlackBuildEnvDialog to edit temporary global and per-SlackBuild environment variables.
 */
void SummaryDialog::onBuildOptionsClicked() {
    QList<SlackBuildEnvItem> items;
    items.reserve(m_builds.size() + m_updateBuilds.size() + m_rebuilds.size());

    auto appendEntries = [&](const QList<PendingPkg> &list, const QString &actionLabel) {
        for (const auto &pkg: list) {
            const QString repo = pkg.repoName.isEmpty() ? tr("Unknown") : pkg.repoName;
            items.append({
                QStringLiteral("%1-%2 (%3 · %4)").arg(pkg.name, pkg.version, repo, actionLabel),
                pkg.sbEnv
            });
        }
    };

    appendEntries(m_builds, tr("Build"));
    appendEntries(m_updateBuilds, tr("Update Build"));
    appendEntries(m_rebuilds, tr("Rebuild"));

    SlackBuildEnvDialog dialog(m_tempGlobalSbEnv, items, this);
    if (dialog.exec() != Accepted)
        return;

    if (const QString newGlobal = dialog.globalEnv(); newGlobal != m_tempGlobalSbEnv) {
        m_tempGlobalSbEnv = newGlobal;
        m_globalSbEnvModified = true;
    }

    const QStringList updatedEnvs = dialog.packageEnvs();
    int idx = 0;

    auto applyEntries = [&](QList<PendingPkg> &list) {
        for (auto &pkg: list) {
            if (idx < updatedEnvs.size())
                pkg.sbEnv = updatedEnvs.at(idx);
            ++idx;
        }
    };

    applyEntries(m_builds);
    applyEntries(m_updateBuilds);
    applyEntries(m_rebuilds);

    rebuildTree();
}

/**
 * @brief Displays a message box if there are no pending package operations; otherwise executes the dialog.
 * @return QDialog::DialogCode indicating acceptance or rejection.
 */
int SummaryDialog::exec() {
    if (totalCount == 0) {
        QMessageBox::information(
            parentWidget(),
            tr("Pending Package Changes"),
            tr("There are no pending package operations.")
        );
        return Rejected;
    }

    return Dialog::exec();
}

/**
 * @brief Populates the tree model with installation/build packages, resolving dependency hierarchies.
 * @param title Section title displayed as the root tree item.
 * @param pkgs List of packages queued for installation or compilation.
 * @return Number of packages added to the group.
 */
int SummaryDialog::addInstallGroup(const QString &title, const QList<PendingPkg> &pkgs) const {
    if (pkgs.isEmpty())
        return 0;

    auto *groupItem = new QStandardItem(title); // NOLINT
    summaryModel->appendRow(groupItem);

    for (const auto &[repoName, repoPkgs]: groupByRepo(pkgs)) {
        auto *repoBranch = new QStandardItem(repoName); // NOLINT
        groupItem->appendRow(repoBranch);

        QHash<QString, QStandardItem *> itemsByName;
        QList<PendingPkg> remaining;

        for (const auto &pkg: repoPkgs) {
            if (pkg.dependencyOf.isEmpty()) {
                auto *pkgItem = new QStandardItem(formatPackageLabel(pkg)); // NOLINT
                repoBranch->appendRow(pkgItem);
                itemsByName.insert(pkg.name, pkgItem);
            } else {
                remaining.append(pkg);
            }
        }

        bool progress = true;
        while (!remaining.isEmpty() && progress) {
            progress = false;
            for (int i = static_cast<int>(remaining.size()) - 1; i >= 0; --i) {
                const PendingPkg &pkg = remaining.at(i);
                if (auto *parentItem = itemsByName.value(pkg.dependencyOf, nullptr)) {
                    auto *depItem = new QStandardItem(formatPackageLabel(pkg)); // NOLINT
                    parentItem->appendRow(depItem);
                    itemsByName.insert(pkg.name, depItem);
                    remaining.removeAt(i);
                    progress = true;
                }
            }
        }

        for (const auto &pkg: remaining) {
            repoBranch->appendRow(new QStandardItem(formatPackageLabel(pkg) + QStringLiteral(" — ") +
                                                    tr("dependency of") + QStringLiteral(" ") + pkg.dependencyOf));
        }
    }

    return static_cast<int>(pkgs.size()); // NOLINT
}

/**
 * @brief Populates the tree model with a categorized package group.
 * @param title Section title displayed as the root tree item.
 * @param pkgs List of packages belonging to this action group.
 * @return Number of packages added to the group.
 */
int SummaryDialog::addGroup(const QString &title, const QList<PendingPkg> &pkgs) const {
    if (pkgs.isEmpty())
        return 0;

    auto *groupItem = new QStandardItem(title); // NOLINT
    summaryModel->appendRow(groupItem);

    for (const auto &[repoName, repoPkgs]: groupByRepo(pkgs)) {
        auto *repoBranch = new QStandardItem(repoName); // NOLINT
        groupItem->appendRow(repoBranch);

        for (const auto &pkg: repoPkgs)
            repoBranch->appendRow(new QStandardItem(formatPackageLabel(pkg)));
    }

    return static_cast<int>(pkgs.size()); // NOLINT
}
