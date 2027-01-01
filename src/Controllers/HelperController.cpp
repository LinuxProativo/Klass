/**
 * @file HelperController.cpp
 * @brief Controller for managing the helper process and communication between the GUI and privileged operations.
 */

#include <QCoreApplication>
#include <QMessageBox>
#include <QTextStream>

#include <Debug.hpp>
#include <HelperController.hpp>
#include <HelperProtocol.hpp>
#include <NewConfigManager.hpp>
#include <SlackwareUtils.hpp>

/**
 * @brief Constructs the helper controller.
 * @param dialog Terminal dialog.
 * @param parent Parent object.
 */
HelperController::HelperController(Terminal *dialog, QObject *parent)
    : QObject(parent), terminalDialog(dialog),
      socketName(QStringLiteral("%1_%2").arg(Protocol::SOCKET_PATH).arg(QCoreApplication::applicationPid())) {
    proc = new Process(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &HelperController::onFinished);

    helperSocket = new QLocalSocket(this);
    helperSocket->setSocketOptions(QLocalSocket::AbstractNamespaceOption);
    connect(helperSocket, &QLocalSocket::errorOccurred, this, &HelperController::onHelperSocketError);
    connect(helperSocket, &QLocalSocket::connected, this, &HelperController::onHelperConnected);
    connect(helperSocket, &QLocalSocket::readyRead, this, &HelperController::onHelperReadyRead);
    connect(helperSocket, &QLocalSocket::disconnected, this, [this] {
        readBuffer.clear();
        if (!helperShutdownRequested && terminalDialog && terminalDialog->isVisible() &&
            !terminalDialog->isFinished()) {
            terminalDialog->setFailed(true);
            emit helperFailed();
        }
    });

    connect(dialog, &Terminal::inputEntered, this, [this](const QByteArray &text) {
        helperSocket->write(Protocol::INPUT + text + Protocol::SEP);
    });

    connect(dialog, &Terminal::cancelOperationRequest, this, [this] {
        helperSocket->write(Protocol::CANCEL_OPERATION + Protocol::SEP);
    });
}

/**
 * @brief Destructor for HelperController.
 */
HelperController::~HelperController() {
    this->blockSignals(true);
    helperShutdownRequested = true;

    if (helperSocket) {
        helperSocket->blockSignals(true);
        if (helperSocket->state() == QLocalSocket::ConnectedState) {
            helperSocket->write(Protocol::QUIT + Protocol::SEP);
            helperSocket->waitForBytesWritten(300);
            helperSocket->disconnectFromServer();
        }
    }

    if (proc->state() != QProcess::NotRunning) {
        if (!proc->waitForFinished(300)) {
            proc->terminate();
            if (!proc->waitForFinished(300)) {
                proc->kill();
                proc->waitForFinished(300);
            }
        }
    }
}

/**
 * @brief Starts or connects to the helper process.
 * @param pending Pending helper action.
 */
void HelperController::setupHelper(const PendingAction pending) {
    pendingAction = pending;
    helperShutdownRequested = true;

    if (helperSocket->state() == QLocalSocket::ConnectedState) {
        Debug::msg("Helper already connected", "HelperController", {DColor::Orange});
        emit helperReady();
        return;
    }

    QTimer::singleShot(350, this, [this] {
        if (proc->state() == QProcess::NotRunning)
            return;

        helperShutdownRequested = false;
        countConnect = 0;
        helperSocket->connectToServer(socketName, QIODevice::ReadWrite);
    });

    QStringList envPrefix;
    const QString appPath = QCoreApplication::applicationFilePath();
    const QString display = qEnvironmentVariable("DISPLAY");
    const QString xauth = qEnvironmentVariable("XAUTHORITY");
    const QString waylandDisplay = qEnvironmentVariable("WAYLAND_DISPLAY");
    const QString xdgRuntime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString xdgSession = qEnvironmentVariable("XDG_SESSION_TYPE");

    if (!display.isEmpty()) envPrefix << QStringLiteral("DISPLAY=%1").arg(display);
    if (!xauth.isEmpty()) envPrefix << QStringLiteral("XAUTHORITY=%1").arg(xauth);
    if (!waylandDisplay.isEmpty()) envPrefix << QStringLiteral("WAYLAND_DISPLAY=%1").arg(waylandDisplay);
    if (!xdgRuntime.isEmpty()) envPrefix << QStringLiteral("XDG_RUNTIME_DIR=%1").arg(xdgRuntime);
    if (!xdgSession.isEmpty()) envPrefix << QStringLiteral("XDG_SESSION_TYPE=%1").arg(xdgSession);
    envPrefix << QStringLiteral("KLASS_HELPER_SOCKET=%1").arg(socketName);

    QStringList args;
    args << "env" << envPrefix << appPath << "--helper";

    proc->start("pkexec", args);
    Debug::msg("pkexec started", "HelperController");
}

/**
 * @brief Handles helper socket connection errors.
 * @param error Socket error.
 */
void HelperController::onHelperSocketError(const QLocalSocket::LocalSocketError error) {
    Q_UNUSED(error)

    if (helperShutdownRequested)
        return;

    if (countConnect >= 150) {
        Debug::msg("Helper connection timeout", "HelperController", {DColor::LightRed});

        QMessageBox::information(
            nullptr,
            tr("Authentication Timeout"),
            tr("Authentication timed out after 30 seconds."));

        if (proc->state() == QProcess::Running)
            proc->kill();

        pendingAction = PendingAction::None;
        countConnect = 0;
        emit helperFailed();
        return;
    }

    ++countConnect;
    QTextStream(stdout) << "\rRetrying " << countConnect;

    QTimer::singleShot(200, this, [this] {
        if (helperShutdownRequested || proc->state() == QProcess::NotRunning)
            return;
        helperSocket->abort();
        helperSocket->connectToServer(socketName, QIODevice::ReadWrite);
    });
}

/**
 * @brief Called when helper socket connects successfully.
 */
void HelperController::onHelperConnected() {
    readBuffer.clear();
    if (helperSocket->state() == QLocalSocket::ConnectedState) {
        Debug::msg("Connected to helper", "HelperController", {DColor::LightGreen});
        emit helperReady();
    }

    helperShutdownRequested = false;
    countConnect = 0;
}

/**
 * @brief Handles pkexec process completion.
 * @param exitCode Process exit code.
 */
void HelperController::onFinished(const int exitCode, const QProcess::ExitStatus) {
    Debug::msg("pkexec exited: " + QString::number(exitCode), "HelperController");
    helperShutdownRequested = true;

    if (const QString err = proc->readAllStandardError(); !err.isEmpty())
        Debug::msg("pkexec stderr: " + err, "HelperController");

    if (helperSocket->state() != QLocalSocket::ConnectedState) {
        pendingAction = PendingAction::None;
        countConnect = 0;
        emit helperFailed();
    }
}

/**
 * @brief Processes messages received from helper.
 */
void HelperController::onHelperReadyRead() {
    readBuffer.append(helperSocket->readAll());
    QByteArray payload;
    qsizetype sepIdx{0};

    while ((sepIdx = readBuffer.indexOf(Protocol::SEP)) != -1) {
        const QByteArray line = readBuffer.left(sepIdx);
        readBuffer.remove(0, sepIdx + 1);
        if (line.isEmpty())
            continue;

        if (Protocol::matchPrefix(line, Protocol::TASK, payload)) {
            if (terminalDialog)
                terminalDialog->writeOutput(payload);
        } else if (Protocol::matchPrefix(line, Protocol::OUTPUT, payload)) {
            if (terminalDialog)
                terminalDialog->writeOutput(payload + "\n");
        } else if (Protocol::matchPrefix(line, Protocol::LOG, payload)) {
            Debug::msg(QString::fromUtf8(payload), "Helper");
        } else if (line == Protocol::UPDATE_DONE) {
            emit updateFinished();
            if (terminalDialog)
                terminalDialog->setFinished(true);
        } else if (Protocol::matchPrefix(line, Protocol::UPDATE_FAILED, payload)) {
            emit updateFailed(QString::fromUtf8(payload));
            if (terminalDialog)
                terminalDialog->setFailed(true);
        } else if (line == Protocol::UPDATE_CANCELLED) {
            emit updateCancelled();
        } else if (line == Protocol::UPDATE_RULES) {
            emit updateRules();
        } else if (line == Protocol::MIRROR_UPDATED) {
            emit mirrorUpdated();
        } else if (line == Protocol::REPOS_ENABLED) {
            emit reposEnabled();
        } else if (line == Protocol::REPOS_DISABLED) {
            emit reposDisabled();
        } else if (line == Protocol::SLACKBUILD_MIRROR_UPDATED) {
            emit slackBuildMirrorUpdated();
        } else if (line == Protocol::SLACKBUILD_REPOS_ENABLED) {
            emit slackBuildReposEnabled();
        } else if (line == Protocol::SLACKBUILD_REPOS_DISABLED) {
            emit slackBuildReposDisabled();
        } else if (line == Protocol::OFFICIAL_BRANCHES_UPDATED) {
            emit officialBranchesUpdated();
        } else if (line == Protocol::REPO_VERIFICATION_SAVED) {
            emit repoVerificationSaved();
        } else if (line == Protocol::ADMIN_CONFIG_SAVED) {
            emit adminConfigSaved();
        } else if (line == Protocol::TRANSACTION_DONE) {
            emit transactionFinished();
            if (terminalDialog)
                terminalDialog->setFinished(true);
        } else if (Protocol::matchPrefix(line, Protocol::TRANSACTION_FAILED, payload)) {
            emit transactionFailed(QString::fromUtf8(payload));
            if (terminalDialog)
                terminalDialog->setFailed(true);
        } else if (line == Protocol::TRANSACTION_CANCELLED) {
            emit transactionCancelled();
        } else if (Protocol::matchPrefix(line, Protocol::VERIFY_ALERT, payload)) {
            if (const QByteArrayList parts = payload.split('|'); parts.size() >= 3) {
                emit verificationAlert(QString::fromUtf8(parts[0]),
                                       QString::fromUtf8(parts[1]),
                                       QString::fromUtf8(parts.mid(2).join('|')));
            }
        } else if (line == Protocol::RESOLVE_NEW_CONFIG_DONE) {
            emit newConfigFinished();
        } else if (Protocol::matchPrefix(line, Protocol::ROOT_CONFIG_DATA, payload)) {
            QString oldText, newText, oldPath, newPath;
            if (NewConfigManager::parseRootConfigResponse(payload, oldText, newText, oldPath, newPath))
                emit rootConfigDataReceived(oldText, newText, oldPath, newPath);
        } else if (Protocol::matchPrefix(line, Protocol::ERROR, payload)) {
            Debug::msg(QString::fromUtf8(payload), "Helper", {DColor::LightRed});
        }
    }
}
