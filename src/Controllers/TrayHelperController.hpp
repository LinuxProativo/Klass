/**
 * @file TrayHelperController.hpp
 * @brief Header for managing the system tray daemon, GUI child process, and tray IPC.
 */

#ifndef TRAYHELPERCONTROLLER_HPP
#define TRAYHELPERCONTROLLER_HPP

#include <QLocalServer>
#include <QLocalSocket>
#include <QObject>
#include <QPointer>
#include <QProcess>

class Klass;
class SysTray;
class UpdateWorker;

/**
 * @class TrayHelperController
 * @brief Coordinates the system tray daemon, background update checks, and IPC with the GUI process.
 */
class TrayHelperController final : public QObject {
    Q_OBJECT

public:
    explicit TrayHelperController(bool startBackground, QObject *parent = nullptr);

    ~TrayHelperController() override;

    [[nodiscard]] static QString serverName();

    static bool notifyExistingInstance();

    static void attachGuiClient(Klass &klass);

private:
    void startGuiProcess();

    void toggleGui();

    void handleClientConnection();

    SysTray *tray{};
    UpdateWorker *checker{};
    QLocalServer *ipcServer{};
    QProcess *guiProcess{};
    QPointer<QLocalSocket> guiSocket{};

    bool hasUpdate{false};
    bool trayIsQuitting{false};
    bool isChecking{false};
    bool guiClosing{false};
    bool reopenAfterClose{false};
};

#endif