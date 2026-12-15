/**
 * Project: Klass Package Manager
 * * Description:
 * This application is a specialized package management utility developed
 * specifically for the Slackware Linux distribution. Its primary purpose
 * is to provide an intuitive interface for users to browse, search, and
 * manage their installed software.
 * * Key Features:
 * - Advanced package categorization to streamline the Slackware experience.
 * - Integration with official repositories and custom local mirrors.
 * - System tray support for minimized operation and background notifications.
 * - Unified interface for database updates and dependency management.
 * * Purpose:
 * Klass aims to simplify Slackware administration by transforming complex
 * terminal-based operations into a clean, categorized, and user-friendly
 * graphical experience.
 */

#include <QCommandLineParser>
#include <QDir>
#include <QLibraryInfo>
#include <QLockFile>
#include <QTranslator>

#include <cstring>
#include <unistd.h>

#include <DefaultPath.hpp>
#include <Fonts.hpp>
#include <Helper.hpp>
#include <InstallPackage.hpp>
#include <Klass.hpp>
#include <SettingsManager.hpp>
#include <StatusIcons.hpp>
#include <SysTray.hpp>
#include <TabActiveStyle.hpp>
#include <UpdateWorker.hpp>
#include <Utils.hpp>
#include <Version.hpp>

inline QString trayIpcServerName() {
    return QStringLiteral("klass_tray_ipc_%1").arg(getuid());
}

/**
 * @brief Loads and installs the application translation file for the current system locale.
 * @param appTr Translator instance kept alive for the application lifetime.
 */
static void loadAppTranslation(QTranslator &appTr) {
    const auto lang = QLocale::system().name();
    if (const auto trFile = DefaultPath::defaultPath(QString("lang/klass_%1.qm").arg(lang));
        appTr.load(trFile)) {
        Debug::msg("Loading translation", "Translator", {trFile, DColor::LightGreen});
        QCoreApplication::installTranslator(&appTr);
    } else {
        Debug::msg("Translation not available", "Translator", {DColor::LightRed});
    }
}

/**
 * @brief Loads and installs Qt's base translation file for standard dialogs and CLI strings.
 * @param qtTr Translator instance kept alive for the application lifetime.
 */
static void loadQtTranslation(QTranslator &qtTr) {
    if (qtTr.load(QLocale::system(), QStringLiteral("qtbase"), QStringLiteral("_"),
                  QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(&qtTr);
    }
}

int main(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--helper") == 0) {
            qunsetenv("QT_QPA_PLATFORMTHEME");
            qunsetenv("QT_STYLE_OVERRIDE");
            qputenv("QT_QPA_PLATFORM", "minimal");
            qputenv("QT_NODBUS", "1");
            qputenv("QT_NO_GLIB", "1");
            qputenv("QT_LOGGING_RULES", "*=false");

            QCoreApplication app(argc, argv);
            Helper h;

            Utils::releaseFreeMemory();
            return QCoreApplication::exec();
        }
    }

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--") == 0)
            break;

        if (std::strcmp(argv[i], "-h") == 0 ||
            std::strcmp(argv[i], "--help") == 0 ||
            std::strcmp(argv[i], "--help-all") == 0 ||
            std::strcmp(argv[i], "-v") == 0 ||
            std::strcmp(argv[i], "--version") == 0) {
            QCoreApplication cliApp(argc, argv);
            QCoreApplication::setApplicationName("Klass");
            QCoreApplication::setOrganizationName(QCoreApplication::applicationName());
            QCoreApplication::setApplicationVersion(VERSION);

            QTranslator qtTranslator, translator;
            loadQtTranslation(qtTranslator);
            loadAppTranslation(translator);

            const QCommandLineOption autoStartOption("autostart", QObject::tr("Start the application in system tray."));
            const QCommandLineOption packageOption(QStringList() << "p" << "package",
                                                   QObject::tr("Install package in system."), "package");

            QCommandLineParser parser;
            parser.addOption(autoStartOption);
            parser.addOption(packageOption);
            parser.addHelpOption();
            parser.addVersionOption();
            parser.process(cliApp);
            return 0;
        }
    }

    QApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings, true);
    QApplication::setAttribute(Qt::AA_CompressHighFrequencyEvents, true);
    QApplication app(argc, argv);

    QApplication::setApplicationName("Klass");
    QApplication::setOrganizationName(QApplication::applicationName());
    QApplication::setApplicationDisplayName(QApplication::applicationName());
    QApplication::setApplicationVersion(VERSION);

    Debug::msg("Program version", "Main", {QApplication::applicationVersion()});
    Debug::msg("Program pid", "Main", {QString::number(QApplication::applicationPid())});

    QTranslator qtTranslator, translator;
    loadAppTranslation(translator);

    const QCommandLineOption autoStartOption("autostart", QObject::tr("Start the application in system tray."));
    const QCommandLineOption packageOption(QStringList() << "p" << "package",
                                           QObject::tr("Install package in system."), "package");

    QCommandLineParser parser;
    parser.addOption(autoStartOption);
    parser.addOption(packageOption);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(app);

    if (parser.isSet(packageOption)) {
        const QString pkgPath = parser.value(packageOption);
        Debug::msg("Starting standalone package installer", "Main", {pkgPath});

        loadQtTranslation(qtTranslator);

        QApplication::setFont(Fonts::getSystemFont());
        QApplication::setStyle(new TabActiveStyle(QApplication::style()));
        auto *installer = new InstallPackage();
        installer->setPackage(pkgPath);
        installer->show();

        return QApplication::exec();
    }

    const QString ipcName = trayIpcServerName();

    QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtimeDir.isEmpty())
        runtimeDir = QDir::tempPath();

    QLockFile lockFile(runtimeDir + QStringLiteral("/klass_tray_%1.lock").arg(getuid()));
    if (!lockFile.tryLock()) {
        qint64 trayPid = -1;
        lockFile.getLockInfo(&trayPid, nullptr, nullptr);
        const bool isGuiChild = (trayPid > 0 && static_cast<qint64>(getppid()) == trayPid);

        if (!isGuiChild) {
            if (!parser.isSet(autoStartOption)) {
                QLocalSocket sock;
                for (int attempt = 0; attempt < 5; ++attempt) {
                    sock.connectToServer(ipcName);
                    if (sock.waitForConnected(100)) {
                        sock.write("OPEN_GUI\n");
                        sock.waitForBytesWritten(300);
                        break;
                    }
                    QThread::msleep(20);
                }
            }
            return 0;
        }

        Debug::msg("GUI instance: Opening Klass GUI", "Main");

        loadQtTranslation(qtTranslator);

        QApplication::setFont(Fonts::getSystemFont());
        QApplication::setStyle(new TabActiveStyle(QApplication::style()));
        StatusIcons::init();
        Klass klass;

        QLocalSocket ipcSocket;
        QObject::connect(&ipcSocket, &QLocalSocket::connected, [&] {
            ipcSocket.write("HELLO_GUI\n");
            ipcSocket.flush();
        });

        QObject::connect(&ipcSocket, &QLocalSocket::readyRead, [&] {
            const QByteArray msg = ipcSocket.readAll();

            if (msg.contains("CHECKING_START")) {
                klass.setCheckingStatus(true);
            }
            if (msg.contains("CHECKING_DONE")) {
                klass.setCheckingStatus(false);
            }
            if (msg.contains("UPDATE\n")) {
                klass.onUpdateAvailable();
            }
            if (msg.contains("RAISE")) {
                if (klass.isMinimized())
                    klass.showNormal();
                else
                    klass.show();
                klass.raise();
                klass.activateWindow();
            }
            if (msg.contains("ASK_QUIT")) {
                if (!klass.requestSafeQuit()) {
                    ipcSocket.write("QUIT_ABORTED\n");
                    ipcSocket.flush();
                }
            }
        });

        QObject::connect(&klass, &Klass::databaseUpdateFinished, [&] {
            if (ipcSocket.state() == QLocalSocket::ConnectedState) {
                ipcSocket.write("UPDATE_DONE\n");
                ipcSocket.flush();
            }
        });

        QObject::connect(&app, &QCoreApplication::aboutToQuit, [&] {
            if (ipcSocket.state() == QLocalSocket::ConnectedState) {
                ipcSocket.write("GUI_CLOSING\n");
                ipcSocket.flush();
            }
        });

        ipcSocket.connectToServer(ipcName);

        if (const SettingsManager sm; sm.startMaximized() || sm.windowMaximize())
            klass.showMaximized();
        else
            klass.show();

        klass.raise();
        klass.activateWindow();

        return QApplication::exec();
    }

    SysTray tray(&app);
    const SettingsManager sm;

    bool hasUpdate = false, trayIsQuitting = false, isChecking = false;
    bool guiClosing = false, reopenAfterClose = false;
    QProcess guiProcess;
    guiProcess.setProcessChannelMode(QProcess::ForwardedChannels);
    QPointer<QLocalSocket> guiSocket;

    UpdateWorker checker(&app);

    QObject::connect(&checker, &UpdateWorker::updateAvailable, &app, [&] {
        isChecking = false;
        hasUpdate = true;
        tray.setUpdateAvailable(true);

        if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            guiSocket->write("CHECKING_DONE\nUPDATE\n");
            guiSocket->flush();
        }
    });

    QObject::connect(&checker, &UpdateWorker::checkStarted, &app, [&] {
        isChecking = true;
        if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            guiSocket->write("CHECKING_START\n");
            guiSocket->flush();
        }
    });

    QObject::connect(&checker, &UpdateWorker::checkFinished, &app, [&] {
        isChecking = false;
        if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            guiSocket->write("CHECKING_DONE\n");
            guiSocket->flush();
        }
    });

    QLocalServer ipcServer(&app);
    ipcServer.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(ipcName);
    ipcServer.listen(ipcName);

    auto startGuiProcess = [&] {
        guiClosing = false;
        reopenAfterClose = false;
        guiProcess.start(QCoreApplication::applicationFilePath(), {});
    };

    auto toggleGui = [&] {
        if (guiProcess.state() == QProcess::NotRunning) {
            startGuiProcess();
        } else if (guiClosing) {
            reopenAfterClose = true;
        } else {
            if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
                guiSocket->write("ASK_QUIT\n");
                guiSocket->flush();
            } else {
                guiProcess.terminate();
            }
        }
    };

    QObject::connect(&ipcServer, &QLocalServer::newConnection, [&] {
        while (QLocalSocket *client = ipcServer.nextPendingConnection()) {
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);

            QObject::connect(client, &QLocalSocket::readyRead, [&, client] {
                const QByteArray msg = client->readAll();

                if (msg.contains("HELLO_GUI")) {
                    guiSocket = client;
                    guiClosing = false;
                    if (hasUpdate)
                        guiSocket->write("UPDATE\n");
                    else if (isChecking)
                        guiSocket->write("CHECKING_START\n");
                    guiSocket->flush();
                }
                if (msg.contains("GUI_CLOSING")) {
                    guiClosing = true;
                }
                if (msg.contains("OPEN_GUI")) {
                    if (guiProcess.state() == QProcess::NotRunning) {
                        startGuiProcess();
                    } else if (guiClosing) {
                        reopenAfterClose = true;
                    } else if (guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
                        guiSocket->write("RAISE\n");
                        guiSocket->flush();
                    }
                    client->disconnectFromServer();
                }
                if (msg.contains("UPDATE_DONE")) {
                    hasUpdate = false;
                    tray.setUpdateAvailable(false);
                    checker.resetState();
                }
                if (msg.contains("QUIT_ABORTED")) {
                    trayIsQuitting = false;
                }
            });
        }
    });

    QObject::connect(&tray, &SysTray::openRequested, [&] {
        toggleGui();
    });

    QObject::connect(&tray, &SysTray::quitRequested, [&] {
        if (guiProcess.state() != QProcess::NotRunning &&
            guiSocket && guiSocket->state() == QLocalSocket::ConnectedState) {
            trayIsQuitting = true;
            guiSocket->write("ASK_QUIT\n");
            guiSocket->flush();
        } else {
            QCoreApplication::quit();
        }
    });

    QObject::connect(&guiProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                     [&](int, QProcess::ExitStatus) {
                         guiClosing = false;
                         if (trayIsQuitting) {
                             QCoreApplication::quit();
                         } else if (reopenAfterClose) {
                             startGuiProcess();
                         }
                     });

    checker.start();
    Utils::releaseFreeMemory();

    const bool isBackground = parser.isSet(autoStartOption) || sm.startMinimized();
    if (!isBackground) {
        startGuiProcess();
    }

    const int ret = QApplication::exec();

    if (guiProcess.state() != QProcess::NotRunning) {
        guiProcess.terminate();
        guiProcess.waitForFinished(1000);
    }

    return ret;
}
