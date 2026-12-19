/**
 * @file TrayProtocol.hpp
 * @brief IPC protocol definitions for SysTray Daemon <-> GUI Child Process communication.
 */

#ifndef TRAYPROTOCOL_HPP
#define TRAYPROTOCOL_HPP

#include <QString>

/**
 * @namespace TrayProtocol
 * @brief Defines socket naming and line-delimited messages exchanged between the tray daemon and GUI instances.
 */
namespace TrayProtocol {
    /// Per-user local IPC server name format (expects UID argument).
    inline const auto IPC_SERVER_PREFIX = QStringLiteral("klass_tray_ipc_%1");

    /// Sent by a duplicate launcher to request opening or focusing the GUI window.
    inline const auto OPEN_GUI = QByteArrayLiteral("OPEN_GUI\n");
    /// Sent by the GUI child process right after connecting to register itself with the tray daemon.
    inline const auto HELLO_GUI = QByteArrayLiteral("HELLO_GUI\n");
    /// Sent by the tray daemon when background update checking starts.
    inline const auto CHECKING_START = QByteArrayLiteral("CHECKING_START\n");
    /// Sent by the tray daemon when background update checking finishes.
    inline const auto CHECKING_DONE = QByteArrayLiteral("CHECKING_DONE\n");
    /// Sent by the tray daemon to notify the GUI that database updates are available.
    inline const auto UPDATE_AVAILABLE = QByteArrayLiteral("UPDATE\n");
    /// Sent by the tray daemon to restore and focus an already open GUI window.
    inline const auto RAISE = QByteArrayLiteral("RAISE\n");
    /// Sent by the tray daemon asking the GUI to validate and close cleanly.
    inline const auto ASK_QUIT = QByteArrayLiteral("ASK_QUIT\n");
    /// Sent by the GUI to inform the tray daemon that the user aborted closing during an active task.
    inline const auto QUIT_ABORTED = QByteArrayLiteral("QUIT_ABORTED\n");
    /// Sent by the GUI after a database update completes so the tray clears its update notification state.
    inline const auto UPDATE_DONE = QByteArrayLiteral("UPDATE_DONE\n");
    /// Sent by the GUI during QCoreApplication::aboutToQuit to signal imminent process exit.
    inline const auto GUI_CLOSING = QByteArrayLiteral("GUI_CLOSING\n");
}

#endif
