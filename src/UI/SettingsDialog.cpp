/**
 * @file SettingsDialog.cpp
 * @brief Implementation of the SettingsDialog interface for application settings.
 */

#include <SettingsDialog.hpp>
#include <Utils.hpp>

/**
 * @brief Main Constructor. Sets up window bounds and groups configuration options across multiple tabs.
 * @param parent Pointer to the parent widget container.
 */
SettingsDialog::SettingsDialog(QWidget *parent) : Dialog(parent, Qt::ApplicationModal) {
    this->setWindowTitle(tr("Settings"));
    this->fixed();

    adminConfigManager = new AdminConfigManager();
    settingsManager = new SettingsManager(); // Aqui não vai this
    interfaceTab = new QWidget(this);

    startupGroup = new QGroupBox(tr("Startup Options"), interfaceTab);
    autostartCheckBox = new QCheckBox(tr("Start application automatically on system boot"), startupGroup);
    autostartCheckBox->setChecked(settingsManager->autostart());
    connect(autostartCheckBox, &QCheckBox::toggled, this, &SettingsDialog::onAutostartToggled);

    hLine = new QFrame(startupGroup);
    hLine->setFrameShape(QFrame::HLine);
    hLine->setFrameShadow(QFrame::Plain);
    hLine->setLineWidth(1);

    QPalette pal = hLine->palette();
    QColor corTextoSistema = pal.color(QPalette::WindowText);
    corTextoSistema.setAlpha(30);
    pal.setColor(QPalette::Dark, corTextoSistema);
    pal.setColor(QPalette::WindowText, corTextoSistema);
    hLine->setPalette(pal);

    startMaximizedCB = new QCheckBox(tr("Start program maximized"), startupGroup);
    startMaximizedCB->setChecked(settingsManager->startMaximized());
    connect(startMaximizedCB, &QCheckBox::toggled, this, &SettingsDialog::onStartMaximizedToggled);

    startMinimizedCB = new QCheckBox(tr("Start program minimized to tray"), startupGroup);
    startMinimizedCB->setChecked(settingsManager->startMinimized());
    connect(startMinimizedCB, &QCheckBox::toggled, this, &SettingsDialog::onStartMinimizedToggled);

    startupLayout = new QVBoxLayout(startupGroup);
    startupLayout->addWidget(autostartCheckBox);
    startupLayout->addWidget(hLine);
    startupLayout->addWidget(startMaximizedCB);
    startupLayout->addWidget(startMinimizedCB);

    updateOptionGroup = new QGroupBox(tr("Update Options"), interfaceTab);
    confirmUpdateCB = new QCheckBox(tr("Show confirmation dialog when selecting all updates"), updateOptionGroup);
    confirmUpdateCB->setChecked(settingsManager->confirmSelectAllUpdates());
    connect(confirmUpdateCB, &QCheckBox::toggled, this, &SettingsDialog::onConfirmSelectUpdatesToggled);

    officialUpdatesOnlyCB = new QCheckBox(tr("Select updates only from official repository"), updateOptionGroup);
    officialUpdatesOnlyCB->setChecked(settingsManager->officialUpdatesOnly());
    connect(officialUpdatesOnlyCB, &QCheckBox::toggled, this, &SettingsDialog::onOfficialUpdatesOnlyToggled);

    ckOnlyOfficialUpdateCB = new QCheckBox(tr("Check for updates only in official repository"), updateOptionGroup);
    ckOnlyOfficialUpdateCB->setChecked(settingsManager->checkOnlyOfficialUpdates());
    connect(ckOnlyOfficialUpdateCB, &QCheckBox::toggled, this, &SettingsDialog::onCheckOnlyOfficialUpdatesToggled);

    bakOrigOverwriteCB = new QCheckBox(tr("Backup existing config (.orig) before applying .new"), updateOptionGroup);
    bakOrigOverwriteCB->setChecked(settingsManager->backupOriginalOnOverwrite());
    connect(bakOrigOverwriteCB, &QCheckBox::toggled, this, &SettingsDialog::onBakOrigOverwriteToggled);

    updateOptionsLayout = new QVBoxLayout(updateOptionGroup);
    updateOptionsLayout->addWidget(confirmUpdateCB);
    updateOptionsLayout->addWidget(officialUpdatesOnlyCB);
    updateOptionsLayout->addWidget(ckOnlyOfficialUpdateCB);
    updateOptionsLayout->addWidget(bakOrigOverwriteCB);

    repoGroup = new QGroupBox(tr("Repository Options"), interfaceTab);
    attachPatchesCB = new QCheckBox(tr("Attach 'patches' repository to official repository"), repoGroup);
    attachPatchesCB->setChecked(settingsManager->attachPatches());
    connect(attachPatchesCB, &QCheckBox::toggled, this, &SettingsDialog::onAttachPatchesToggled);

    attachTestingCB = new QCheckBox(tr("Attach 'testing' repository to official repository"), repoGroup);
    attachTestingCB->setChecked(settingsManager->attachTesting());
    connect(attachTestingCB, &QCheckBox::toggled, this, &SettingsDialog::onAttachTestingToggled);

    includeSlackBuildsCB = new QCheckBox(tr("Include SlackBuilds in 'All Packages' tab"), repoGroup);
    includeSlackBuildsCB->setChecked(settingsManager->includeSlackBuildsInAll());
    connect(includeSlackBuildsCB, &QCheckBox::toggled, this, &SettingsDialog::onIncludeSlackBuildsToggled);

    repoLayout = new QVBoxLayout(repoGroup);
    repoLayout->addWidget(attachPatchesCB);
    repoLayout->addWidget(attachTestingCB);
    repoLayout->addWidget(includeSlackBuildsCB);

    interfaceLayout = new QVBoxLayout(interfaceTab);
    interfaceLayout->addWidget(startupGroup);
    interfaceLayout->addWidget(updateOptionGroup);
    interfaceLayout->addWidget(repoGroup);
    interfaceLayout->addStretch();

    commandsTab = new QWidget(this);
    downloadCommandsGroup = new QGroupBox(tr("Download Options"), commandsTab);

    downloadMethodLabel = new QLabel(tr("Download Command:"), downloadCommandsGroup);
    downloadMethodCombo = new QComboBox(downloadCommandsGroup);
    downloadMethodCombo->addItem(tr("Native"));
    // downloadMethodCombo->addItem(QStringLiteral("wget")); // TODO Add support
    // downloadMethodCombo->addItem(QStringLiteral("aria2c")); // TODO Add support

    extraParamsLabel = new QLabel(tr("Extra Parameters:"), downloadCommandsGroup);
    extraParamsEdit = new QLineEdit(downloadCommandsGroup);
    extraParamsEdit->setPlaceholderText(tr("e.g. -c --timeout=30"));

    downloadCommandsLayout = new QVBoxLayout(downloadCommandsGroup);
    downloadCommandsLayout->addWidget(downloadMethodLabel);
    downloadCommandsLayout->addWidget(downloadMethodCombo);
    downloadCommandsLayout->addSpacing(10);
    downloadCommandsLayout->addWidget(extraParamsLabel);
    downloadCommandsLayout->addWidget(extraParamsEdit);

    commandsLayout = new QVBoxLayout(commandsTab);
    commandsLayout->addWidget(downloadCommandsGroup);
    commandsLayout->addStretch();

    adminTab = new QWidget(this);
    verificationGroup = new QGroupBox(tr("Verifications"), adminTab);

    verifySignatureCB = new QCheckBox(tr("Enable signature verification"), verificationGroup);
    verifyChecksumCB = new QCheckBox(tr("Enable checksum verification"), verificationGroup);

    preferredChecksumLabel = new QLabel(tr("Preferred Algorithm:"), verificationGroup);
    checksumComboBox = new QComboBox(verificationGroup);
    checksumComboBox->addItem(QStringLiteral("MD5"));

    checksumSelectLayout = new QHBoxLayout();
    checksumSelectLayout->addWidget(preferredChecksumLabel);
    checksumSelectLayout->addWidget(checksumComboBox);
    checksumSelectLayout->addStretch();

    verificationLayout = new QVBoxLayout(verificationGroup);
    verificationLayout->addWidget(verifySignatureCB);
    verificationLayout->addWidget(verifyChecksumCB);
    verificationLayout->addLayout(checksumSelectLayout);

    cacheGroup = new QGroupBox(tr("Package Cache Options"), adminTab);
    keepCacheCB = new QCheckBox(tr("Keep downloaded package files (.txz) in cache"), cacheGroup);

    cacheLayout = new QVBoxLayout(cacheGroup);
    cacheLayout->addWidget(keepCacheCB);

    slackBuildEnvGroup = new QGroupBox(tr("SlackBuild Build Options"), adminTab);
    slackBuildEnvLabel = new QLabel(tr("Global Environment Variables:"), slackBuildEnvGroup);
    slackBuildEnvEdit = new QLineEdit(slackBuildEnvGroup);
    slackBuildEnvEdit->setPlaceholderText(tr("e.g. MAKEFLAGS=-j8 PKGTYPE=tgz"));

    slackBuildEnvLayout = new QVBoxLayout(slackBuildEnvGroup);
    slackBuildEnvLayout->addWidget(slackBuildEnvLabel);
    slackBuildEnvLayout->addWidget(slackBuildEnvEdit);

    postInstallGroup = new QGroupBox(tr("Post-Installation Tasks"), adminTab);
    postInstallList = new QListWidget(postInstallGroup);
    postInstallList->setSelectionMode(QAbstractItemView::NoSelection);

    addPostInstallTask(tr("Update man database (mandb)"), PostInstallTask::UpdateManDb);
    addPostInstallTask(tr("Update MIME database"), PostInstallTask::UpdateMimeDatabase);
    addPostInstallTask(tr("Update desktop database"), PostInstallTask::UpdateDesktopDatabase);
    addPostInstallTask(tr("Update GTK icon cache"), PostInstallTask::UpdateGtkIconCache);
    addPostInstallTask(tr("Update GRUB bootloader"), PostInstallTask::UpdateGrub);
    addPostInstallTask(tr("Update LILO bootloader"), PostInstallTask::UpdateLilo);
    addPostInstallTask(tr("Update ELILO bootloader"), PostInstallTask::UpdateElilo);
    addPostInstallTask(tr("Generate initrd for generic kernel"), PostInstallTask::GenerateInitrd);
    addPostInstallTask(tr("Reinstall VirtualBox kernel modules"), PostInstallTask::ReinstallVBoxModules);

    syncAdminWidgets();

    connect(downloadMethodCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &SettingsDialog::onDownloadMethodChanged);
    connect(extraParamsEdit, &QLineEdit::editingFinished, this,
            [this] { onExtraParamsChanged(extraParamsEdit->text()); });
    connect(verifySignatureCB, &QCheckBox::toggled, this, &SettingsDialog::onVerifySignatureToggled);
    connect(verifyChecksumCB, &QCheckBox::toggled, this, &SettingsDialog::onVerifyChecksumToggled);
    connect(checksumComboBox, &QComboBox::currentTextChanged, this, &SettingsDialog::onPreferredChecksumChanged);
    connect(keepCacheCB, &QCheckBox::toggled, this, &SettingsDialog::onKeepCacheToggled);
    connect(slackBuildEnvEdit, &QLineEdit::editingFinished, this,
            [this] { onSlackBuildGlobalEnvChanged(slackBuildEnvEdit->text()); });
    connect(postInstallList, &QListWidget::itemChanged, this, &SettingsDialog::onPostInstallItemChanged);

    postInstallLayout = new QVBoxLayout(postInstallGroup);
    postInstallLayout->addWidget(postInstallList);

    adminLayout = new QVBoxLayout(adminTab);
    adminLayout->addWidget(verificationGroup);
    adminLayout->addWidget(cacheGroup);
    adminLayout->addWidget(slackBuildEnvGroup);
    adminLayout->addWidget(postInstallGroup);
    adminLayout->addStretch();

    tabWidget = new QTabWidget(this);
    tabWidget->addTab(interfaceTab, tr("Interface"));
    tabWidget->addTab(commandsTab, tr("External Commands"));
    tabWidget->addTab(adminTab, tr("Administrative Actions"));

    mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(tabWidget);
}

/**
 * @brief Destructor explicitly deallocating administrative and persistent configuration handlers.
 */
SettingsDialog::~SettingsDialog() {
    delete adminConfigManager;
    delete settingsManager;
}

/**
 * @brief Reloads /etc/klass/klass.conf after helper confirmation and updates all administrative widgets.
 */
void SettingsDialog::syncAdminConfig() const {
    adminConfigManager->load();
    syncAdminWidgets();
}

/**
 * @brief Synchronizes administrative UI controls with the persisted adminConfigManager state without emitting signals.
 */
void SettingsDialog::syncAdminWidgets() const {
    {
        const QSignalBlocker b1(downloadMethodCombo);
        const QSignalBlocker b2(extraParamsEdit);
        if (const int methodIdx = downloadMethodCombo->findText(adminConfigManager->downloadCommand()); methodIdx != -1)
            downloadMethodCombo->setCurrentIndex(methodIdx);
        else
            downloadMethodCombo->setCurrentIndex(0);

        extraParamsEdit->setText(adminConfigManager->downloadExtraParams());
        const bool isExternal = downloadMethodCombo->currentIndex() != 0;
        extraParamsLabel->setEnabled(isExternal);
        extraParamsEdit->setEnabled(isExternal);
    }

    {
        const QSignalBlocker b1(verifySignatureCB);
        const QSignalBlocker b2(verifyChecksumCB);
        const QSignalBlocker b3(checksumComboBox);
        const QSignalBlocker b4(keepCacheCB);
        const QSignalBlocker b5(slackBuildEnvEdit);

        verifySignatureCB->setChecked(adminConfigManager->verifySignature());
        verifyChecksumCB->setChecked(adminConfigManager->verifyChecksum());
        preferredChecksumLabel->setEnabled(verifyChecksumCB->isChecked());
        checksumComboBox->setEnabled(verifyChecksumCB->isChecked());
        checksumComboBox->setCurrentText(adminConfigManager->preferredChecksum());
        keepCacheCB->setChecked(adminConfigManager->keepCache());
        slackBuildEnvEdit->setText(adminConfigManager->slackBuildGlobalEnv());
    }

    {
        const QSignalBlocker bList(postInstallList);
        for (int i = 0; i < postInstallList->count(); ++i) {
            if (QListWidgetItem *item = postInstallList->item(i)) {
                const auto task = static_cast<PostInstallTask>(item->data(Qt::UserRole).toInt());
                item->setCheckState(adminConfigManager->postInstallTask(task) ? Qt::Checked : Qt::Unchecked);
            }
        }
    }
}

/**
 * @brief Slot triggered when the option to keep .orig backup files is toggled.
 * @param checked True to preserve .orig backups, false to delete old files directly.
 */
void SettingsDialog::onBakOrigOverwriteToggled(const bool checked) const {
    settingsManager->backupOriginalOnOverwrite(checked);
}

/**
 * @brief Helper to append a checkable maintenance task item to the post-installation list.
 * @param label Visual description of the maintenance action.
 * @param task The task enumeration identifier.
 */
void SettingsDialog::addPostInstallTask(const QString &label, const PostInstallTask task) const {
    auto *item = new QListWidgetItem(label, postInstallList); //NOLINT
    item->setData(Qt::UserRole, static_cast<int>(task));
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(adminConfigManager->postInstallTask(task) ? Qt::Checked : Qt::Unchecked);
}

/**
 * @brief Slot triggered immediately when the autostart option is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onAutostartToggled(const bool checked) const {
    settingsManager->autostart(checked);
    Utils::setAutostart(checked);
}

/**
 * @brief Slot triggered when start maximized option is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onStartMaximizedToggled(const bool checked) const {
    settingsManager->startMaximized(checked);
    if (checked && startMinimizedCB->isChecked())
        startMinimizedCB->setChecked(false);
}

/**
 * @brief Slot triggered when start minimized option is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onStartMinimizedToggled(const bool checked) const {
    settingsManager->startMinimized(checked);
    if (checked && startMaximizedCB->isChecked())
        startMaximizedCB->setChecked(false);
}

/**
 * @brief Slot triggered when confirmation dialog before selecting all updates is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onConfirmSelectUpdatesToggled(const bool checked) const {
    settingsManager->confirmSelectAllUpdates(checked);
}

/**
 * @brief Slot triggered when official updates only option is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onOfficialUpdatesOnlyToggled(const bool checked) const {
    settingsManager->officialUpdatesOnly(checked);
}

/**
 * @brief Slot triggered when official check updates only option is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onCheckOnlyOfficialUpdatesToggled(const bool checked) const {
    settingsManager->checkOnlyOfficialUpdates(checked);
}

/**
 * @brief Slot triggered immediately when attaching the patches repository is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onAttachPatchesToggled(const bool checked) {
    settingsManager->attachPatches(checked);
    emit settingsChanged();
}

/**
 * @brief Slot triggered immediately when attaching the testing repository is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onAttachTestingToggled(const bool checked) {
    settingsManager->attachTesting(checked);
    emit settingsChanged();
}

/**
 * @brief Slot triggered when the download backend command changes.
 * @param index Index of the selected command.
 */
void SettingsDialog::onDownloadMethodChanged(const int index) {
    const QString cmd = index == 0 ? QStringLiteral("Native") : downloadMethodCombo->itemText(index);
    if (cmd == adminConfigManager->downloadCommand())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setDownloadCommand(cmd);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when additional download parameters are modified.
 * @param params The raw arguments string.
 */
void SettingsDialog::onExtraParamsChanged(const QString &params) {
    const QString trimmed = params.trimmed();
    if (trimmed == adminConfigManager->downloadExtraParams())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setDownloadExtraParams(trimmed);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when signature verification is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onVerifySignatureToggled(const bool checked) {
    if (checked == adminConfigManager->verifySignature())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setVerifySignature(checked);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when checksum verification is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onVerifyChecksumToggled(const bool checked) {
    if (checked == adminConfigManager->verifyChecksum())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setVerifyChecksum(checked);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when preferred checksum algorithm is changed.
 * @param checksum The selected checksum algorithm name.
 */
void SettingsDialog::onPreferredChecksumChanged(const QString &checksum) {
    if (checksum == adminConfigManager->preferredChecksum())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setPreferredChecksum(checksum);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when keeping downloaded package cache option is toggled.
 * @param checked True if cache should be preserved, false if cache should be cleaned after installation.
 */
void SettingsDialog::onKeepCacheToggled(const bool checked) {
    if (checked == adminConfigManager->keepCache())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setKeepCache(checked);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when persistent global SlackBuild environment variables are modified.
 * @param env Space-separated KEY=VALUE string.
 */
void SettingsDialog::onSlackBuildGlobalEnvChanged(const QString &env) {
    const QString trimmed = env.trimmed();
    if (trimmed == adminConfigManager->slackBuildGlobalEnv())
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setSlackBuildGlobalEnv(trimmed);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered when any item in the post-installation tasks list changes its check state.
 * @param item The modified item in the list widget.
 */
void SettingsDialog::onPostInstallItemChanged(const QListWidgetItem *item) {
    if (!item) return;

    const auto task = static_cast<PostInstallTask>(item->data(Qt::UserRole).toInt());
    const bool isChecked = (item->checkState() == Qt::Checked);
    if (isChecked == adminConfigManager->postInstallTask(task))
        return;

    AdminConfigManager candidate = *adminConfigManager;
    candidate.setPostInstallTask(task, isChecked);
    syncAdminWidgets();
    emit adminConfigSaveRequested(candidate.serializePayload());
}

/**
 * @brief Slot triggered immediately when including SlackBuilds in 'All Packages' is toggled.
 * @param checked True if enabled, false otherwise.
 */
void SettingsDialog::onIncludeSlackBuildsToggled(const bool checked) {
    settingsManager->includeSlackBuildsInAll(checked);
    emit settingsChanged();
}
