/**
 * @file InstallPackage.cpp
 * @brief Implementation of standalone Slackware package inspection and installation dialog.
 */

#include <QFileInfo>
#include <QMessageBox>

#include <AdminConfigManager.hpp>
#include <HelperProtocol.hpp>
#include <InstallPackage.hpp>
#include <Mirrors.hpp>
#include <RepoVerificationManager.hpp>
#include <RepositoryTabUtils.hpp>
#include <SlackwareUtils.hpp>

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

        pendingShowTerminal = true;
        pendingPayload = lastTransactionPayload;
        pendingTerminalTitle = lastTerminalTitle;
        helper->setupHelper(PendingAction::None);
    });

    connect(helper, &HelperController::helperReady, this, [this] {
        if (pendingPayload.isEmpty())
            return;

        if (pendingShowTerminal) {
            terminalDialog->setWindowTitle(pendingTerminalTitle);
            terminalDialog->setOperationRequest(true);
            terminalDialog->show();
        }

        helper->socket()->write(pendingPayload + Protocol::SEP);
        pendingPayload.clear();
        pendingShowTerminal = true;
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

    connect(helper, &HelperController::verificationAlert, this, &InstallPackage::handleVerificationAlert);
}

/**
 * @brief Prompts the user when package verification fails or checksum/signature files are missing,
 *        offering in a single dialog to disable verification, remove the failing repository, or cancel.
 * @param alertType Alert identifier (MISSING_PKG_ASC, MISSING_PKG_CHECKSUM, PKG_SIG_ERROR).
 * @param repo Repository associated with the package.
 * @param detail File name associated with the alert.
 */
void InstallPackage::handleVerificationAlert(const QString &alertType, const QString &repo, const QString &detail) {
    QTimer::singleShot(0, this, [this, alertType, repo, detail] {
        QWidget *dlgParent = (terminalDialog && terminalDialog->isVisible())
                                 ? static_cast<QWidget *>(terminalDialog)
                                 : static_cast<QWidget *>(this);

        QString message;
        if (alertType == QLatin1String("MISSING_PKG_ASC")) {
            message = tr("No OpenPGP signature (.asc) was found for package '%1' in repository '%2'.\n\n"
                         "Choose what you want to do:")
                      .arg(detail, repo);
        } else if (alertType == QLatin1String("MISSING_PKG_CHECKSUM")) {
            message = tr("No checksum was found for package '%1' in repository '%2'.\n\n"
                         "If you still want to use this package anyway, you can disable verification or remove the repository:")
                      .arg(detail, repo);
        } else if (alertType == QLatin1String("PKG_SIG_ERROR")) {
            message = tr("OpenPGP signature verification failed for package '%1' in repository '%2'.\n\n"
                         "Choose what you want to do:")
                      .arg(detail, repo);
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
            pendingShowTerminal = false;
            if (repo == SLACKBUILD_OFFICIAL) {
                pendingPayload = Protocol::SET_SLACKBUILD_MIRROR;
            } else if (SlackUtils::isOfficialSubBranch(repo)) {
                Mirrors::OfficialBranches branches = Mirrors::loadOfficialBranches();
                if (SlackUtils::isPastureRepo(repo)) branches.pasture = false;
                else if (SlackUtils::isTestingRepo(repo)) branches.testing = false;
                else if (SlackUtils::isExtraRepo(repo)) branches.extra = false;
                pendingPayload = Protocol::SET_OFFICIAL_BRANCHES +
                                 QStringLiteral("pasture=%1;testing=%2;extra=%3")
                                 .arg(branches.pasture ? QStringLiteral("true") : QStringLiteral("false"),
                                      branches.testing ? QStringLiteral("true") : QStringLiteral("false"),
                                      branches.extra ? QStringLiteral("true") : QStringLiteral("false"))
                                 .toUtf8();
            } else {
                bool isThirdPartySlackBuild = false;
                for (const auto &sb: Mirrors::listActiveSlackBuilds()) {
                    if (sb.name == repo) {
                        isThirdPartySlackBuild = true;
                        break;
                    }
                }
                pendingPayload = (isThirdPartySlackBuild ? Protocol::DISABLE_SLACKBUILD_REPOS : Protocol::DISABLE_REPOS) +
                                 repo.toUtf8();
            }
            helper->setupHelper(PendingAction::None);
            emit requestAnalysis(currentPackagePath);
            return;
        }

        if (!SlackUtils::isOfficialRepo(repo) && !repo.isEmpty()) {
            RepoVerificationEntry entry = RepoVerificationManager::getVerification(repo);
            if (alertType == QLatin1String("MISSING_PKG_ASC") || alertType == QLatin1String("PKG_SIG_ERROR"))
                entry.verifySig = false;
            else if (alertType == QLatin1String("MISSING_PKG_CHECKSUM"))
                entry.verifyChecksum = false;

            pendingShowTerminal = false;
            pendingPayload = Protocol::SET_REPO_VERIFICATION +
                             QStringLiteral("%1,%2,%3,%4,%5")
                             .arg(entry.repo,
                                  entry.verifySig ? QStringLiteral("true") : QStringLiteral("false"),
                                  entry.verifyChecksumSig ? QStringLiteral("true") : QStringLiteral("false"),
                                  entry.verifyChecksum ? QStringLiteral("true") : QStringLiteral("false"),
                                  entry.preferredChecksum)
                             .toUtf8();
            helper->setupHelper(PendingAction::None);
        } else {
            AdminConfigManager cfg;
            if (alertType == QLatin1String("MISSING_PKG_ASC") || alertType == QLatin1String("PKG_SIG_ERROR"))
                cfg.setVerifySignature(false);
            else if (alertType == QLatin1String("MISSING_PKG_CHECKSUM"))
                cfg.setVerifyChecksum(false);

            pendingShowTerminal = false;
            pendingPayload = Protocol::SET_ADMIN_CONFIG + cfg.serializePayload().toUtf8();
            helper->setupHelper(PendingAction::None);
        }
    });
}

/**
 * @brief Dispatches Install, Upgrade, Downgrade, or Reinstall transaction along with repository dependencies.
 */
void InstallPackage::onActionClicked() {
    ensureHelper();

    QStringList installEntries;
    installEntries.reserve(dependenciesToInstall.size() + 1);

    for (const auto &dep: dependenciesToInstall) {
        installEntries.append(QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8")
            .arg(dep.name, dep.version, dep.repo, dep.category,
                 dep.downloadUrl, dep.ascUrl, dep.md5, dep.ascMd5));
    }

    const QString localEntry = QStringLiteral("%1|%2|%3|Local|%4|||")
            .arg(metadata.name, metadata.version,
                 metadata.mappedRepository, currentPackagePath);

    QString reinstallEntry;
    if (isInstalled && installedVersion == metadata.version)
        reinstallEntry = localEntry;
    else
        installEntries.append(localEntry);

    QByteArray payload = Protocol::TRANSACTION;
    if (!installEntries.isEmpty())
        payload += QByteArray("INSTALL=") + installEntries.join(u',').toUtf8() + ';';
    if (!reinstallEntry.isEmpty())
        payload += QByteArray("REINSTALL=") + reinstallEntry.toUtf8() + ';';

    pendingShowTerminal = true;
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

    const QString entry = QStringLiteral("%1|%2|%3|||||")
            .arg(metadata.name, installedVersion, metadata.mappedRepository);

    pendingShowTerminal = true;
    pendingPayload = Protocol::TRANSACTION + QStringLiteral("REMOVE=%1;").arg(entry).toUtf8();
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
