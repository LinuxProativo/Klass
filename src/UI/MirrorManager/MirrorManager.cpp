/**
 * @file MirrorManager.cpp
 * @brief Provides a dialog for managing the official Slackware mirror, third-party repositories, and SlackBuilds.
 */

#include <QHeaderView>

#include <CustomRepoDialog.hpp>
#include <MirrorManager.hpp>
#include <MirrorPickerDialog.hpp>
#include <RepoPlusPickerDialog.hpp>
#include <RepoVerificationDialog.hpp>

/**
 * @brief Constructs the mirror manager dialog.
 * @param parent Parent widget.
 */
MirrorManager::MirrorManager(QWidget *parent) : Dialog(parent) {
    this->setWindowTitle(tr("Repository Manager"));
    this->setMinimumSize(800, 450);
    this->fixed();

    tabWidget = new QTabWidget(this);
    repositoriesTab = new QWidget(tabWidget);

    officialMirror = new QLineEdit(repositoriesTab);
    officialMirror->setReadOnly(true);
    officialMirror->setPlaceholderText(tr("No official mirror configured."));

    btnChange = new QPushButton(tr("Change") + "...", repositoriesTab);
    btnAddCustomOfficial = new QPushButton(tr("Add Custom"), repositoriesTab);

    connect(btnChange, &QPushButton::clicked, this, &MirrorManager::onChangeClicked);
    connect(btnAddCustomOfficial, &QPushButton::clicked, this, &MirrorManager::onAddCustomOfficialClicked);

    officialLayout = new QHBoxLayout();
    officialLayout->addWidget(officialMirror);
    officialLayout->addWidget(btnChange);
    officialLayout->addWidget(btnAddCustomOfficial);

    checkPasture = new QCheckBox(tr("Enable Pasture"), repositoriesTab);
    checkTesting = new QCheckBox(tr("Enable Testing"), repositoriesTab);
    checkExtra = new QCheckBox(tr("Enable Extra"), repositoriesTab);

    auto handleBranchToggle = [this](QCheckBox *cb, const bool isPasture, const bool isTesting, const bool isExtra) {
        const bool desired = cb->isChecked();
        const Mirrors::OfficialBranches target{
            isPasture ? desired : checkPasture->isChecked(),
            isTesting ? desired : checkTesting->isChecked(),
            isExtra ? desired : checkExtra->isChecked()
        };
        {
            const QSignalBlocker blocker(cb);
            cb->setChecked(!desired);
        }
        emit officialBranchesChanged(target);
    };

    connect(checkPasture, &QCheckBox::toggled, this, [handleBranchToggle, this] {
        handleBranchToggle(checkPasture, true, false, false);
    });
    connect(checkTesting, &QCheckBox::toggled, this, [handleBranchToggle, this] {
        handleBranchToggle(checkTesting, false, true, false);
    });
    connect(checkExtra, &QCheckBox::toggled, this, [handleBranchToggle, this] {
        handleBranchToggle(checkExtra, false, false, true);
    });

    officialBranchesLayout = new QHBoxLayout();
    officialBranchesLayout->addWidget(checkPasture);
    officialBranchesLayout->addWidget(checkTesting);
    officialBranchesLayout->addWidget(checkExtra);
    officialBranchesLayout->addStretch();

    btnAdd = new QPushButton(tr("Add") + "...", repositoriesTab);
    btnAddCustomThird = new QPushButton(tr("Add Custom"), repositoriesTab);
    btnRemove = new QPushButton(tr("Remove"), repositoriesTab);
    btnVerification = new QPushButton(tr("Verifications") + "...", repositoriesTab);

    btnRemove->setEnabled(false);
    btnVerification->setEnabled(false);

    connect(btnAdd, &QPushButton::clicked, this, &MirrorManager::onAddClicked);
    connect(btnAddCustomThird, &QPushButton::clicked, this, &MirrorManager::onAddCustomThirdClicked);
    connect(btnRemove, &QPushButton::clicked, this, &MirrorManager::onRemoveClicked);
    connect(btnVerification, &QPushButton::clicked, this, &MirrorManager::onVerificationClicked);

    model = new QStandardItemModel(this);
    model->setHorizontalHeaderLabels({tr("Repository"), tr("URL")});

    repositoryList = new TableView(repositoriesTab);
    repositoryList->setModel(model);
    repositoryList->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    connect(repositoryList->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &MirrorManager::updateSelectionButtons);

    buttonLayout = new QVBoxLayout();
    buttonLayout->addWidget(btnAdd);
    buttonLayout->addWidget(btnAddCustomThird);
    buttonLayout->addWidget(btnRemove);
    buttonLayout->addStretch();
    buttonLayout->addWidget(btnVerification);

    repositoryLayout = new QHBoxLayout();
    repositoryLayout->addWidget(repositoryList);
    repositoryLayout->addLayout(buttonLayout);

    repoTabLayout = new QVBoxLayout(repositoriesTab);
    repoTabLayout->setSpacing(5);
    repoTabLayout->addWidget(new QLabel(tr("Official Slackware Mirror"), repositoriesTab));
    repoTabLayout->addLayout(officialLayout);
    repoTabLayout->addLayout(officialBranchesLayout);
    repoTabLayout->addSpacing(10);
    repoTabLayout->addWidget(new QLabel(tr("Third-party Repositories"), repositoriesTab));
    repoTabLayout->addLayout(repositoryLayout);

    slackBuildsTab = new QWidget(tabWidget);
    officialSlackBuild = new QLineEdit(slackBuildsTab);
    officialSlackBuild->setReadOnly(true);
    officialSlackBuild->setPlaceholderText(tr("No official SlackBuild repository configured."));

    btnChangeSlackBuild = new QPushButton(tr("Change") + "...", slackBuildsTab);
    connect(btnChangeSlackBuild, &QPushButton::clicked, this, &MirrorManager::onChangeSlackBuildClicked);

    sbOfficialLayout = new QHBoxLayout();
    sbOfficialLayout->addWidget(officialSlackBuild);
    sbOfficialLayout->addWidget(btnChangeSlackBuild);

    btnAddSlackBuild = new QPushButton(tr("Add") + "...", slackBuildsTab);
    btnRemoveSlackBuild = new QPushButton(tr("Remove"), slackBuildsTab);
    btnRemoveSlackBuild->setEnabled(false);

    connect(btnAddSlackBuild, &QPushButton::clicked, this, &MirrorManager::onAddSlackBuildClicked);
    connect(btnRemoveSlackBuild, &QPushButton::clicked, this, &MirrorManager::onRemoveSlackBuildClicked);

    sbModel = new QStandardItemModel(this);
    sbModel->setHorizontalHeaderLabels({tr("Repository"), tr("URL"), tr("Tag")});

    slackBuildList = new TableView(slackBuildsTab);
    slackBuildList->setModel(sbModel);
    slackBuildList->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    slackBuildList->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    slackBuildList->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    slackBuildList->horizontalHeader()->setStretchLastSection(false);
    connect(slackBuildList->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &MirrorManager::updateSelectionButtons);

    sbButtonLayout = new QVBoxLayout();
    sbButtonLayout->addWidget(btnAddSlackBuild);
    sbButtonLayout->addWidget(btnRemoveSlackBuild);
    sbButtonLayout->addStretch();

    sbRepositoryLayout = new QHBoxLayout();
    sbRepositoryLayout->addWidget(slackBuildList);
    sbRepositoryLayout->addLayout(sbButtonLayout);

    sbTabLayout = new QVBoxLayout(slackBuildsTab);
    sbTabLayout->setSpacing(5);
    sbTabLayout->addWidget(new QLabel(tr("Official SlackBuild Repository (SlackBuild)"), slackBuildsTab));
    sbTabLayout->addLayout(sbOfficialLayout);
    sbTabLayout->addSpacing(10);
    sbTabLayout->addWidget(new QLabel(tr("Third-party SlackBuild Repositories"), slackBuildsTab));
    sbTabLayout->addLayout(sbRepositoryLayout);

    tabWidget->addTab(repositoriesTab, tr("Repositories"));
    tabWidget->addTab(slackBuildsTab, tr("SlackBuilds"));

    mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(tabWidget);

    populate();
}

/**
 * @brief Destructor that purges repository table models and releases associated item structures.
 */
MirrorManager::~MirrorManager() {
    if (model)
        model->clear();
    if (sbModel)
        sbModel->clear();
}

/**
 * @brief Updates the enabled state of action buttons based on table selections.
 */
void MirrorManager::updateSelectionButtons() const {
    const bool hasRepoSelection = !repositoryList->selectionModel()->selectedRows().isEmpty();
    btnRemove->setEnabled(hasRepoSelection);
    btnVerification->setEnabled(hasRepoSelection);

    const bool hasSbSelection = !slackBuildList->selectionModel()->selectedRows().isEmpty();
    btnRemoveSlackBuild->setEnabled(hasSbSelection);
}

/**
 * @brief Updates the model by adding or replacing third-party mirror entries.
 * @param entries List of third-party mirror entries containing names and URLs.
 */
void MirrorManager::thirdMirrorUpdate(const QList<Mirrors::MirrorPlusEntry> &entries) {
    for (const auto &[name, url]: entries) {
        if (const QList<QStandardItem *> found = model->findItems(name, Qt::MatchExactly, 0); !found.isEmpty()) {
            model->setItem(found.first()->row(), 1, new QStandardItem(url));
        } else {
            model->appendRow({new QStandardItem(name), new QStandardItem(url)});
        }
    }
    pending_update = true;
}

/**
 * @brief Removes third-party mirrors from the model by their names.
 * @param names List of mirror names to be found and removed.
 */
void MirrorManager::thirdMirrorUpdate(const QStringList &names) {
    for (const QString &name: names) {
        for (const QList<QStandardItem *> i = model->findItems(name, Qt::MatchExactly, 0);
             const QStandardItem *item: i)
            model->removeRow(item->row());
    }
    pending_update = true;
}

/**
 * @brief Populates both tabs with the current mirror and SlackBuild configuration.
 */
void MirrorManager::populate() const {
    const auto [url, country] = Mirrors::activeOne();
    officialMirror->setText(url);

    model->setRowCount(0);
    for (const Mirrors::MirrorPlusEntry &entry: Mirrors::listActive())
        model->appendRow({new QStandardItem(entry.name), new QStandardItem(entry.url)});

    const auto branches = Mirrors::loadOfficialBranches();
    const QSignalBlocker b1(checkPasture);
    const QSignalBlocker b2(checkTesting);
    const QSignalBlocker b3(checkExtra);

    checkPasture->setChecked(branches.pasture);
    checkTesting->setChecked(branches.testing);
    checkExtra->setChecked(branches.extra);

    officialSlackBuild->setText(Mirrors::activeSlackBuild());

    sbModel->setRowCount(0);
    for (const auto &entry: Mirrors::listActiveSlackBuilds()) {
        auto *tagItem = new QStandardItem(entry.tag.isEmpty() ? QStringLiteral("-") : entry.tag); // NOLINT
        tagItem->setTextAlignment(Qt::AlignCenter);
        sbModel->appendRow({new QStandardItem(entry.name), new QStandardItem(entry.url), tagItem});
    }
}

/**
 * @brief Opens a dialog to change the official or active repository mirror.
 */
void MirrorManager::onChangeClicked() {
    if (MirrorPickerDialog picker(this); picker.exec() == Accepted)
        emit mirrorChangeRequested(picker.selectedMirror());
}

/**
 * @brief Opens a custom dialog to enter an official mirror URL manually.
 */
void MirrorManager::onAddCustomOfficialClicked() {
    if (CustomRepoDialog dialog(Mode::OfficialMirror, this); dialog.exec() == Accepted)
        emit mirrorChangeRequested(dialog.url());
}

/**
 * @brief Opens a dialog to add or enable third-party (Slackpkg+) repositories.
 */
void MirrorManager::onAddClicked() {
    if (RepoPlusPickerDialog picker(this); picker.exec() == Accepted)
        emit reposEnable(picker.selectedRepos());
}

/**
 * @brief Opens a custom dialog to enter a third-party repository name and URL manually.
 */
void MirrorManager::onAddCustomThirdClicked() {
    if (CustomRepoDialog dialog(Mode::ThirdPartyRepo, this); dialog.exec() == Accepted)
        emit reposEnable({{dialog.name(), dialog.url()}});
}

/**
 * @brief Collects selected repositories from the list and requests their removal.
 */
void MirrorManager::onRemoveClicked() {
    const QModelIndexList selected = repositoryList->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QStringList names;
    for (const QModelIndex &idx: selected)
        names << model->item(idx.row(), 0)->text();

    emit reposRemoved(names);
}

/**
 * @brief Opens the verification settings dialog for the currently selected third-party repository.
 */
void MirrorManager::onVerificationClicked() {
    const QModelIndexList selected = repositoryList->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    const QString repoName = model->item(selected.first().row(), 0)->text();
    RepoVerificationDialog dialog(repoName, this);

    const auto currentVerif = RepoVerificationManager::getVerification(repoName);
    dialog.setVerifySignature(currentVerif.verifySig);
    dialog.setVerifyChecksumSignature(currentVerif.verifyChecksumSig);
    dialog.setVerifyChecksum(currentVerif.verifyChecksum);
    dialog.setPreferredChecksum(currentVerif.preferredChecksum);

    if (dialog.exec() == Accepted) {
        RepoVerificationEntry entry;
        entry.repo = repoName;
        entry.verifySig = dialog.verifySignature();
        entry.verifyChecksumSig = dialog.verifyChecksumSignature();
        entry.verifyChecksum = dialog.verifyChecksum();
        entry.preferredChecksum = dialog.preferredChecksum();

        emit repoVerificationChanged(entry);
    }
}

/**
 * @brief Opens a dialog to manually set or change the official SlackBuild repository URL.
 */
void MirrorManager::onChangeSlackBuildClicked() {
    CustomRepoDialog dialog(Mode::OfficialSlackBuild, this);
    dialog.setUrl(officialSlackBuild->text());
    if (dialog.exec() == Accepted)
        emit slackBuildMirrorChangeRequested(dialog.url());
}

/**
 * @brief Opens a dialog to manually add a third-party SlackBuild repository (name and URL).
 */
void MirrorManager::onAddSlackBuildClicked() {
    if (CustomRepoDialog dialog(Mode::ThirdPartySlackBuild, this); dialog.exec() == Accepted)
        emit slackBuildReposEnable({{dialog.name(), dialog.url(), dialog.tag()}});
}

/**
 * @brief Collects selected third-party SlackBuild repositories and requests their removal.
 */
void MirrorManager::onRemoveSlackBuildClicked() {
    const QModelIndexList selected = slackBuildList->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QStringList names;
    for (const QModelIndex &idx: selected)
        names << sbModel->item(idx.row(), 0)->text();

    emit slackBuildReposRemoved(names);
}

/**
 * @brief Handles the event triggered when the dialog is shown.
 * @param event Pointer to the QShowEvent object containing event parameters.
 */
void MirrorManager::showEvent(QShowEvent *event) {
    populate();
    updateSelectionButtons();
    Dialog::showEvent(event);
}

/**
 * @brief Emits dialogClosed signal when the dialog is hidden or closed.
 * @param event Pointer to the QHideEvent object.
 */
void MirrorManager::hideEvent(QHideEvent *event) {
    Dialog::hideEvent(event);
    emit dialogClosed();
}
