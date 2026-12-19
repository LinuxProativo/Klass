/**
 * @file TrayHelperController.cpp
 * @brief Implementation of TrayHelperController for tray daemon and GUI IPC orchestration.
 */

#include <QCoreApplication>
#include <QThread>

#include <unistd.h>

#include <Klass.hpp>
#include <SlackwareUtils.hpp>
#include <SysTray.hpp>
#include <TrayHelperController.hpp>
#include <UpdateWorker.hpp>
#include <Utils.hpp>

/**
 * @brief Returns the per-user local socket name used for Tray <-> GUI IPC.
 * @return Formatted IPC socket name.
 */
QString TrayHelperController::serverName() {
    return TrayProtocol::IPC_SERVER_PREFIX.arg(getuid());
}

/**
 * @brief Attempts to notify an already-running tray instance to open or raise the GUI.
 * @return True if the message was delivered to the active instance, false otherwise.
 */
bool TrayHelperController::notifyExistingInstance() {
    QLocalSocket sock;
    const QString ipcName = serverName();

    for (int attempt = 0; attempt < 5; ++attempt) {
        sock.connectToServer(ipcName);
        if (sock.waitForConnected(100)) {
            sock.write(TrayProtocol::OPEN_GUI);
            sock.waitForBytesWritten(300);
            return true;
        }
        QThread::msleep(20);
    }

    return false;
}

/**
 * @brief Connects a GUI child process to the tray IPC server and wires window/status synchronization.
 * @param klass Reference to the main application window instance.
 */
void TrayHelperController::attachGuiClient(Klass &klass) {
    auto *ipcSocket = new QLocalSocket(&klass);

    connect(ipcSocket, &QLocalSocket::connected, ipcSocket, [ipcSocket] {
        ipcSocket->write(TrayProtocol::HELLO_GUI);
        ipcSocket->flush();
    });

    connect(ipcSocket, &QLocalSocket::readyRead, ipcSocket, [ipcSocket, &klass] {
        const QByteArray msg = ipcSocket->readAll();

        if (msg.contains(TrayProtocol::CHECKING_START)) {
            klass.setCheckingStatus(true);
        }
        if (msg.contains(TrayProtocol::CHECKING_DONE)) {
            klass.setCheckingStatus(false);
        }
        if (msg.contains(TrayProtocol::UPDATE_AVAILABLE)) {
            klass.onUpdateAvailable();
        }
        if (msg.contains(TrayProtocol::RAISE)) {
            if (klass.isMinimized())
                klass.showNormal();
            else
                klass.show();
            klass.raise();
            klass.activateWindow();
        }
        if (msg.contains(TrayProtocol::ASK_QUIT)) {
            if (!klass.requestSafeQuit()) {
                ipcSocket->write(TrayProtocol::QUIT_ABORTED);
                ipcSocket->flush();
            }
        }
    });

    connect(&klass, &Klass::databaseUpdateFinished, ipcSocket, [ipcSocket] {
        if (ipcSocket->state() == QLocalSocket::ConnectedState) {
            ipcSocket->write(TrayProtocol::UPDATE_DONE);
            ipcSocket->flush();
        }
    });

    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, ipcSocket, [ipcSocket] {
        if (ipcSocket->state() == QLocalSocket::ConnectedState) {
            ipcSocket->write(TrayProtocol::GUI_CLOSING);
            ipcSocket->flush();
        }
    });

    ipcSocket->connectToServer(serverName());
}

/**
 * @brief Constructs the tray daemon controller, starts the update worker, and opens the GUI if requested.
 * @param startBackground True to remain minimized in the tray without launching the GUI immediately.
 * @param parent Optional parent QObject.
 */
TrayHelperController::TrayHelperController(const bool startBackground, QObject *parent) : QObject(parent) {
    tray = new SysTray(this);

    guiProcess = new QProcess(this);
    guiProcess->setProcessChannelMode(QProcess::ForwardedChannels);

    checker = new UpdateWorker(this);

    connect(checker, &UpdateWorker::updateAvailable, this, [this] {
        isChecking = false;
        hasUpdate = true;
        tray->setUpdateAvailable(true);

        if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            guiSocket->write(TrayProtocol::CHECKING_DONE + TrayProtocol::UPDATE_AVAILABLE);
            guiSocket->flush();
        }
    });

    connect(checker, &UpdateWorker::checkStarted, this, [this] {
        isChecking = true;
        if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            guiSocket->write(TrayProtocol::CHECKING_START);
            guiSocket->flush();
        }
    });

    connect(checker, &UpdateWorker::checkFinished, this, [this] {
        isChecking = false;
        if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            guiSocket->write(TrayProtocol::CHECKING_DONE);
            guiSocket->flush();
        }
    });

    const QString ipcName = serverName();
    ipcServer = new QLocalServer(this);
    ipcServer->setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(ipcName);
    ipcServer->listen(ipcName);

    connect(ipcServer, &QLocalServer::newConnection, this, &TrayHelperController::handleClientConnection);
    connect(tray, &SysTray::openRequested, this, &TrayHelperController::toggleGui);

    connect(tray, &SysTray::quitRequested, this, [this] {
        if (guiProcess->state() != QProcess::NotRunning &&
            guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            trayIsQuitting = true;
            guiSocket->write(TrayProtocol::ASK_QUIT);
            guiSocket->flush();
        } else {
            QCoreApplication::quit();
        }
    });

    connect(guiProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int, QProcess::ExitStatus) {
                guiClosing = false;
                if (trayIsQuitting) {
                    QCoreApplication::quit();
                } else if (reopenAfterClose) {
                    startGuiProcess();
                }
            });

    checker->start();
    Utils::releaseFreeMemory();

    if (!startBackground)
        startGuiProcess();
}

/**
 * @brief Destructor ensuring any running GUI child process is terminated cleanly.
 */
TrayHelperController::~TrayHelperController() {
    reopenAfterClose = false;
    trayIsQuitting = false;

    if (guiProcess) {
        guiProcess->blockSignals(true);
        if (guiProcess->state() != QProcess::NotRunning) {
            guiProcess->terminate();
            guiProcess->waitForFinished(1000);
        }
    }
}

/**
 * @brief Launches the GUI child process.
 */
void TrayHelperController::startGuiProcess() {
    guiClosing = false;
    reopenAfterClose = false;
    guiProcess->start(QCoreApplication::applicationFilePath(), {});
}

/**
 * @brief Toggles GUI visibility or requests a clean shutdown when already open.
 */
void TrayHelperController::toggleGui() {
    if (guiProcess->state() == QProcess::NotRunning) {
        startGuiProcess();
    } else if (guiClosing) {
        reopenAfterClose = true;
    } else if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
        guiSocket->write(TrayProtocol::ASK_QUIT);
        guiSocket->flush();
    } else {
        guiProcess->terminate();
    }
}

/**
 * @brief Processes incoming local socket connections from GUI instances or duplicate launchers.
 */
void TrayHelperController::handleClientConnection() {
    while (QLocalSocket *client = ipcServer->nextPendingConnection()) {
        connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);

        connect(client, &QLocalSocket::readyRead, this, [this, client] {
            const QByteArray msg = client->readAll();

            if (msg.contains(TrayProtocol::HELLO_GUI)) {
                guiSocket = client;
                guiClosing = false;
                if (hasUpdate)
                    guiSocket->write(TrayProtocol::UPDATE_AVAILABLE);
                else if (isChecking)
                    guiSocket->write(TrayProtocol::CHECKING_START);
                guiSocket->flush();
            }
            if (msg.contains(TrayProtocol::GUI_CLOSING)) {
                guiClosing = true;
            }
            if (msg.contains(TrayProtocol::OPEN_GUI)) {
                if (guiProcess->state() == QProcess::NotRunning) {
                    startGuiProcess();
                } else if (guiClosing) {
                    reopenAfterClose = true;
                } else if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
                    guiSocket->write(TrayProtocol::RAISE);
                    guiSocket->flush();
                }
                client->disconnectFromServer();
            }
            if (msg.contains(TrayProtocol::UPDATE_DONE)) {
                hasUpdate = false;
                tray->setUpdateAvailable(false);
                checker->resetState();
            }
            if (msg.contains(TrayProtocol::QUIT_ABORTED)) {
                trayIsQuitting = false;
            }
        });
    }
}