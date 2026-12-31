/**
 * @file InstallPackage.cpp
 * @brief Implementation of standalone Slackware package inspection and installation dialog.
 */

#include <QFileInfo>

#include <HelperProtocol.hpp>
#include <InstallPackage.hpp>
#include <RepositoryTabUtils.hpp>
#include <SlackwareUtils.hpp>
#include <TransactionPkg.hpp>

/**
 * @brief Constructs the InstallPackage dialog, initializes UI layout and background worker.
 * @param parent Optional parent widget.
 */
InstallPackage::InstallPackage(QWidget *parent) : Dialog(parent, Qt::NonModal) {
    this->setWindowTitle(tr("Install Package"));
    this->setMinimumSize(800, 450);

    QFont baseFont = this->font();
    baseFont.setBold(true);

    const QFont boldSectionFont = baseFont;
    baseFont.setPointSizeF(baseFont.pointSizeF() + 3.0);

    lblName = new QLabel(tr("Loading package..."), this);
    lblName->setFont(baseFont);

    lblStatusRight = new QLabel(this);
    lblStatusRight->setFont(baseFont);
    lblStatusRight->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    headerTopLayout = new QHBoxLayout();
    headerTopLayout->setContentsMargins(0, 0, 0, 0);
    headerTopLayout->addWidget(lblName);
    headerTopLayout->addStretch();
    headerTopLayout->addWidget(lblStatusRight);

    lblVersionAndRepo = new QLabel(this);

    missingBox = new QWidget(this);
    missingLayout = new QVBoxLayout(missingBox);
    missingLayout->setContentsMargins(0, 4, 0, 4);
    missingLayout->setSpacing(2);

    lblMissingTitle = new QLabel(tr("Missing packages (not in repositories):"), missingBox);
    lblMissingTitle->setFont(boldSectionFont);

    lblMissingList = new QLabel(missingBox);
    QPalette redPalette = lblMissingList->palette();
    redPalette.setColor(QPalette::WindowText, COLOR_RED);
    lblMissingList->setPalette(redPalette);

    missingLayout->addWidget(lblMissingTitle);
    missingLayout->addWidget(lblMissingList);
    missingBox->setVisible(false);

    toInstallBox = new QWidget(this);
    toInstallLayout = new QVBoxLayout(toInstallBox);
    toInstallLayout->setContentsMargins(0, 4, 0, 4);
    toInstallLayout->setSpacing(2);

    lblToInstallTitle = new QLabel(tr("Dependencies to be installed:"), toInstallBox);
    lblToInstallTitle->setFont(boldSectionFont);

    lblToInstallList = new QLabel(toInstallBox);
    QPalette yellowPalette = lblToInstallList->palette();
    yellowPalette.setColor(QPalette::WindowText, COLOR_YELLOW);
    lblToInstallList->setPalette(yellowPalette);

    toInstallLayout->addWidget(lblToInstallTitle);
    toInstallLayout->addWidget(lblToInstallList);
    toInstallBox->setVisible(false);

    txtDescription = new QTextEdit(this);
    txtDescription->setReadOnly(true);
    txtDescription->setLineWrapMode(QTextEdit::WidgetWidth);
    txtDescription->setPlainText(tr("Reading package archive..."));

    btnAction = new QPushButton(tr("Install"), this);
    btnRemove = new QPushButton(tr("Remove"), this);

    btnAction->setEnabled(false);
    btnRemove->setVisible(false);

    connect(btnAction, &QPushButton::clicked, this, &InstallPackage::onActionClicked);
    connect(btnRemove, &QPushButton::clicked, this, &InstallPackage::onRemoveClicked);

    buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    buttonLayout->addWidget(btnAction);
    buttonLayout->addWidget(btnRemove);

    mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(headerTopLayout);
    mainLayout->addWidget(lblVersionAndRepo);
    mainLayout->addSpacing(4);
    mainLayout->addWidget(missingBox);
    mainLayout->addWidget(toInstallBox);
    mainLayout->addWidget(txtDescription);
    mainLayout->addLayout(buttonLayout);

    worker = new InstallPackageWorker();
    worker->moveToThread(&workerThread);
    connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
    connect(this, &InstallPackage::requestAnalysis, worker, &InstallPackageWorker::analyze);
    connect(worker, &InstallPackageWorker::analysisFinished, this, &InstallPackage::onAnalysisFinished);

    workerThread.start();
}

/**
 * @brief Destructor stopping background worker thread and tearing down helper resources cleanly.
 */
InstallPackage::~InstallPackage() {
    workerThread.quit();
    workerThread.wait();

    delete helper;
    helper = nullptr;

    delete terminalDialog;
    terminalDialog = nullptr;
}

/**
 * @brief Lazily instantiates Terminal and HelperController only when an operation is requested.
 */
void InstallPackage::ensureHelper() {
    if (helper)
        return;

    terminalDialog = new Terminal(this);
    helper = new HelperController(terminalDialog, this);

    connect(terminalDialog, &Terminal::retryRequested, this, [this] {
        if (lastTransactionPayload.isEmpty())
            return;

        pendingPayload = lastTransactionPayload;
        pendingTerminalTitle = lastTerminalTitle;
        helper->setupHelper(PendingAction::None);
    });

    connect(helper, &HelperController::helperReady, this, [this] {
        if (pendingPayload.isEmpty())
            return;

        terminalDialog->resetTerminal();
        terminalDialog->setWindowTitle(pendingTerminalTitle);
        terminalDialog->setOperationRequest(true);
        terminalDialog->show();

        helper->socket()->write(pendingPayload + Protocol::SEP);
        pendingPayload.clear();
    });

    connect(helper, &HelperController::transactionFinished, this, [this] {
        btnAction->setEnabled(false);
        btnRemove->setEnabled(false);
        emit requestAnalysis(currentPackagePath);
    });

    connect(helper, &HelperController::transactionFailed, this, [this] {
        emit requestAnalysis(currentPackagePath);
    });

    connect(helper, &HelperController::transactionCancelled, this, [this] {
        emit requestAnalysis(currentPackagePath);
    });
}

/**
 * @brief Dispatches Install, Upgrade, Downgrade, or Reinstall transaction along with repository dependencies.
 */
void InstallPackage::onActionClicked() {
    ensureHelper();

    QList<TransactionPkg> installList;
    installList.reserve(dependenciesToInstall.size() + 1);

    for (const auto &dep: dependenciesToInstall) {
        TransactionPkg pkg;
        pkg.name = dep.name;
        pkg.version = dep.version;
        pkg.repoName = dep.repo;
        pkg.category = dep.category;
        pkg.fullDownloadUrl = dep.downloadUrl;
        pkg.ascUrl = dep.ascUrl;
        pkg.md5sum = dep.md5;
        pkg.ascMd5sum = dep.ascMd5;
        installList.append(std::move(pkg));
    }

    TransactionPkg localPkg;
    localPkg.name = metadata.name;
    localPkg.version = metadata.version;
    localPkg.repoName = metadata.mappedRepository;
    localPkg.category = QStringLiteral("Local");
    localPkg.fullDownloadUrl = currentPackagePath;

    QList<TransactionPkg> reinstallList;
    if (isInstalled && installedVersion == metadata.version)
        reinstallList.append(std::move(localPkg));
    else
        installList.append(std::move(localPkg));

    QByteArray payload = Protocol::TRANSACTION;
    if (!installList.isEmpty())
        payload += QByteArray("INSTALL=") + TransactionPkg::serializeList(installList) + ';';
    if (!reinstallList.isEmpty())
        payload += QByteArray("REINSTALL=") + TransactionPkg::serializeList(reinstallList) + ';';

    pendingPayload = payload;
    lastTransactionPayload = payload;
    pendingTerminalTitle = btnAction->text() + QStringLiteral(": ") + metadata.name;
    lastTerminalTitle = pendingTerminalTitle;
    helper->setupHelper(PendingAction::None);
}

/**
 * @brief Dispatches package removal transaction to the privileged helper.
 */
void InstallPackage::onRemoveClicked() {
    ensureHelper();

    TransactionPkg removePkg;
    removePkg.name = metadata.name;
    removePkg.version = installedVersion;
    removePkg.repoName = metadata.mappedRepository;

    pendingPayload = Protocol::TRANSACTION + QByteArray("REMOVE=") +
                     TransactionPkg::serializeList({removePkg}) + ';';
    lastTransactionPayload = pendingPayload;
    pendingTerminalTitle = tr("Remove") + QStringLiteral(": ") + metadata.name;
    lastTerminalTitle = pendingTerminalTitle;
    helper->setupHelper(PendingAction::None);
}

/**
 * @brief Sets the package path and dispatches analysis to the worker thread.
 * @param packageFilePath Absolute path to the package archive.
 */
void InstallPackage::setPackage(const QString &packageFilePath) {
    currentPackagePath = packageFilePath;
    this->setWindowTitle(tr("Package") + QStringLiteral(": %1").arg(QFileInfo(packageFilePath).fileName()));
    emit requestAnalysis(packageFilePath);
}

/**
 * @brief Receives analysis results from background thread and updates the UI state.
 * @param meta Parsed package metadata.
 * @param installed True if package name exists in installed packages.
 * @param installedVer Installed version string if present.
 * @param toInstallDeps Dependencies located in repositories ready for installation.
 * @param unresolvableDeps Required dependencies that could not be found anywhere.
 */
void InstallPackage::onAnalysisFinished(const PackageMetadata &meta, const bool installed, const QString &installedVer,
                                        const QList<DependencyResolution> &toInstallDeps,
                                        const QStringList &unresolvableDeps) {
    metadata = meta;
    isInstalled = installed;
    installedVersion = installedVer;
    dependenciesToInstall = toInstallDeps;

    if (!metadata.isValid) {
        lblName->setText(metadata.name.isEmpty() ? QFileInfo(currentPackagePath).fileName() : metadata.name);
        lblVersionAndRepo->setText(tr("Invalid Slackware Package"));

        QPalette statusPal = lblStatusRight->palette();
        statusPal.setColor(QPalette::WindowText, COLOR_RED);
        lblStatusRight->setPalette(statusPal);
        lblStatusRight->setText(tr("Invalid Package"));

        missingBox->setVisible(false);
        toInstallBox->setVisible(false);
        btnAction->setText(tr("Install"));
        btnAction->setEnabled(false);
        btnRemove->setVisible(false);

        txtDescription->setPlainText(metadata.validationError);
        return;
    }

    lblName->setText(metadata.name);

    const bool hasDifferentInstalledVer = isInstalled && installedVersion != metadata.version;
    const QString versionDisplay = hasDifferentInstalledVer
                                       ? QStringLiteral("%1 ⟶ %2").arg(installedVersion, metadata.version)
                                       : metadata.version;

    lblVersionAndRepo->setText(tr("Version") + QStringLiteral(": %1   |   ").arg(versionDisplay) +
                               tr("Repository") + QStringLiteral(": %2").arg(metadata.mappedRepository));

    QPalette statusPal = lblStatusRight->palette();

    if (!unresolvableDeps.isEmpty()) {
        statusPal.setColor(QPalette::WindowText, COLOR_RED);
        lblStatusRight->setPalette(statusPal);
        lblStatusRight->setText(tr("Missing dependencies"));
    } else if (!isInstalled) {
        statusPal.setColor(QPalette::WindowText, COLOR_YELLOW);
        lblStatusRight->setPalette(statusPal);
        lblStatusRight->setText(tr("Not installed"));
    } else if (installedVersion == metadata.version) {
        statusPal.setColor(QPalette::WindowText, COLOR_GREEN);
        lblStatusRight->setPalette(statusPal);
        lblStatusRight->setText(tr("Installed"));
    } else if (RepositoryTabUtils::isVersionNewer(installedVersion, metadata.version)) {
        statusPal.setColor(QPalette::WindowText, COLOR_YELLOW);
        lblStatusRight->setPalette(statusPal);
        lblStatusRight->setText(tr("Outdated"));
    } else {
        statusPal.setColor(QPalette::WindowText, COLOR_BLUE);
        lblStatusRight->setPalette(statusPal);
        lblStatusRight->setText(tr("Updatable"));
    }

    if (isInstalled) {
        btnRemove->setVisible(true);
        btnRemove->setEnabled(true);

        if (installedVersion == metadata.version) {
            btnAction->setText(tr("Reinstall"));
        } else if (RepositoryTabUtils::isVersionNewer(installedVersion, metadata.version)) {
            btnAction->setText(tr("Downgrade"));
        } else {
            btnAction->setText(tr("Upgrade"));
        }
    } else {
        btnAction->setText(tr("Install"));
        btnRemove->setVisible(false);
    }

    txtDescription->setPlainText(metadata.cleanDescription.isEmpty()
                                     ? tr("No description available.")
                                     : metadata.cleanDescription);

    if (!unresolvableDeps.isEmpty()) {
        QStringList formattedMissing;
        formattedMissing.reserve(unresolvableDeps.size());

        for (const QString &dep: unresolvableDeps)
            formattedMissing.append(QStringLiteral("  • ") + dep);

        lblMissingList->setText(formattedMissing.join(u'\n'));
        missingBox->setVisible(true);
        btnAction->setEnabled(false);
    } else {
        missingBox->setVisible(false);
        btnAction->setEnabled(true);
    }

    if (!dependenciesToInstall.isEmpty()) {
        QStringList formattedToInstall;
        formattedToInstall.reserve(dependenciesToInstall.size());

        for (const auto &dep: dependenciesToInstall)
            formattedToInstall.append(QStringLiteral("  • %1 (%2)").arg(dep.name, dep.repo));

        lblToInstallList->setText(formattedToInstall.join(u'\n'));
        toInstallBox->setVisible(true);
    } else {
        toInstallBox->setVisible(false);
    }
}

/**
 * @brief Intercepts close events to confirm cancellation if a helper transaction is still in progress.
 * @param event Close event parameters.
 */
void InstallPackage::closeEvent(QCloseEvent *event) {
    if (terminalDialog && terminalDialog->isVisible() && !terminalDialog->isFinished()) {
        if (!terminalDialog->confirmIfNeeded()) {
            event->ignore();
            return;
        }
    }
    Dialog::closeEvent(event);
}
