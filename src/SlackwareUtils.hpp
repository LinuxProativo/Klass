/**
 * @file SlackwareUtils.hpp
 * @brief Global constants, IPC protocols, and system paths for the Klass Package Manager.
 */

#ifndef SLACKWARE_DEFINES_HPP
#define SLACKWARE_DEFINES_HPP

#include <QColor>
#include <QStandardPaths>

namespace Protocol {
    // Socket & framing
    inline const auto SOCKET_PATH = QStringLiteral("klass_helper_socket");
    inline constexpr char SEP = '\x1E';

    // Stream prefixes
    inline const auto TASK = QByteArrayLiteral("TASK:");
    inline const auto OUTPUT = QByteArrayLiteral("OUT:");
    inline const auto LOG = QByteArrayLiteral("LOG:");
    inline const auto ERROR = QByteArrayLiteral("ERR:");
    inline const auto INPUT = QByteArrayLiteral("INPUT:");

    // Client -> Helper commands
    inline const auto CANCEL = QByteArrayLiteral("CANCEL");
    inline const auto QUIT = QByteArrayLiteral("QUIT");
    inline const auto CANCEL_OPERATION = QByteArrayLiteral("CANCEL_OPERATION");
    inline const auto UPDATE = QByteArrayLiteral("UPDATE");
    inline const auto SET_MIRROR = QByteArrayLiteral("SETMIRROR:");
    inline const auto ENABLE_REPOS = QByteArrayLiteral("ENABLEREPOS:");
    inline const auto DISABLE_REPOS = QByteArrayLiteral("DISABLEREPOS:");
    inline const auto SET_OFFICIAL_BRANCHES = QByteArrayLiteral("SETOFFICIALBRANCHES:");
    inline const auto SET_REPO_VERIFICATION = QByteArrayLiteral("SETREPOVERIFICATION:");
    inline const auto ADD_RULE = QByteArrayLiteral("ADDRULE:");
    inline const auto ADD_RULES = QByteArrayLiteral("ADDRULES:");
    inline const auto DEL_RULES = QByteArrayLiteral("DELRULES:");
    inline const auto EDIT_RULE = QByteArrayLiteral("EDITRULE:");
    inline const auto TRANSACTION = QByteArrayLiteral("TRANSACTION:");
    inline const auto SET_ADMIN_CONFIG = QByteArrayLiteral("SETADMINCONFIG:");
    inline const auto RESOLVE_NEW_CONFIG = QByteArrayLiteral("RESOLVENEWCONFIG:");
    inline const auto READ_CONFIG_FILES = QByteArrayLiteral("READ_CONFIG_FILES:");

    // Helper -> Client events / responses
    inline const auto UPDATE_DONE = QByteArrayLiteral("UPDATE_DONE");
    inline const auto UPDATE_RULES = QByteArrayLiteral("UPDATE_RULES");
    inline const auto MIRROR_UPDATED = QByteArrayLiteral("MIRROR_UPDATED");
    inline const auto REPOS_ENABLED = QByteArrayLiteral("REPOS_ENABLED");
    inline const auto REPOS_DISABLED = QByteArrayLiteral("REPOS_DISABLED");
    inline const auto OFFICIAL_BRANCHES_UPDATED = QByteArrayLiteral("OFFICIAL_BRANCHES_UPDATED");
    inline const auto REPO_VERIFICATION_SAVED = QByteArrayLiteral("REPO_VERIFICATION_SAVED");
    inline const auto ADMIN_CONFIG_SAVED = QByteArrayLiteral("ADMIN_CONFIG_SAVED");
    inline const auto TRANSACTION_DONE = QByteArrayLiteral("TRANSACTION_DONE");
    inline const auto RESOLVE_NEW_CONFIG_DONE = QByteArrayLiteral("RESOLVE_NEW_CONFIG_DONE");
    inline const auto ROOT_CONFIG_DATA = QByteArrayLiteral("ROOT_CONFIG_DATA:");

    /**
     * @brief Checks whether a message begins with a protocol prefix and extracts its payload.
     * @param msg Incoming raw message buffer.
     * @param prefix Expected protocol prefix.
     * @param payload Output byte array receiving the substring after @p prefix.
     * @return True if @p msg starts with @p prefix, false otherwise.
     */
    [[nodiscard]] inline bool matchPrefix(const QByteArray &msg, const QByteArray &prefix, QByteArray &payload) {
        if (!msg.startsWith(prefix))
            return false;
        payload = msg.mid(prefix.size());
        return true;
    }
}

namespace TrayProtocol {
    inline const auto IPC_SERVER_PREFIX = QStringLiteral("klass_tray_ipc_%1");

    inline const auto OPEN_GUI = QByteArrayLiteral("OPEN_GUI\n");
    inline const auto HELLO_GUI = QByteArrayLiteral("HELLO_GUI\n");
    inline const auto CHECKING_START = QByteArrayLiteral("CHECKING_START\n");
    inline const auto CHECKING_DONE = QByteArrayLiteral("CHECKING_DONE\n");
    inline const auto UPDATE_AVAILABLE = QByteArrayLiteral("UPDATE\n");
    inline const auto RAISE = QByteArrayLiteral("RAISE\n");
    inline const auto ASK_QUIT = QByteArrayLiteral("ASK_QUIT\n");
    inline const auto QUIT_ABORTED = QByteArrayLiteral("QUIT_ABORTED\n");
    inline const auto UPDATE_DONE = QByteArrayLiteral("UPDATE_DONE\n");
    inline const auto GUI_CLOSING = QByteArrayLiteral("GUI_CLOSING\n");
}

// Locals
inline const auto KLASS_DATABASE = QStringLiteral("/var/lib/klass/database/");
inline const auto KLASS_PACKAGES = QStringLiteral("/var/lib/klass/packages/");
inline const auto KLASS_SLACKBUILDS_DB = QStringLiteral("/var/lib/klass/slackbuilds_database/");
inline const auto KLASS_SLACKBUILDS = QStringLiteral("/var/lib/klass/slackbuilds/");
inline const auto SLACK_PACKAGES = QStringLiteral("/var/lib/pkgtools/packages/");
inline const auto SLACKPKG_MIRRORS = QStringLiteral("/etc/slackpkg/mirrors");
inline const auto CONFIG_PATH = QStringLiteral("/etc/klass/klass.conf");
inline const auto HOME_CONFIG = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
inline const auto AUTOSTART_CONFIG = HOME_CONFIG + QStringLiteral("/autostart");
inline const auto DESKTOP_FILE = QStringLiteral("klass.desktop");

// Repositories
inline const auto SLACK_OFICIAL = QStringLiteral("Slackware");
inline const auto SLACK_PATCHES = QStringLiteral("Slackware-Patches");
inline const auto SLACK_PASTURE = QStringLiteral("Slackware-Pasture");
inline const auto SLACK_TESTING = QStringLiteral("Slackware-Testing");
inline const auto SLACK_EXTRA = QStringLiteral("Slackware-Extra");
inline const auto SLACK_OTHERS = QStringLiteral("Uncategorized");
inline const auto ALL_REPOSITORIES = QStringLiteral("Multiple");

// Colors
inline constexpr auto COLOR_PURPLE = QColor(134, 67, 194);
inline constexpr auto COLOR_BLUE = QColor(61, 174, 233);
inline constexpr auto COLOR_GREEN = QColor(46, 204, 113);
inline constexpr auto COLOR_YELLOW = QColor(253, 188, 75);
inline constexpr auto COLOR_ORANGE = QColor(246, 116, 0);
inline constexpr auto COLOR_RED = QColor(218, 68, 83);

namespace SlackUtils {
    inline bool isOfficialRepo(const QString &r) {
        return r == SLACK_OFICIAL || r == SLACK_PATCHES || r == SLACK_EXTRA || r == SLACK_TESTING || r == SLACK_PASTURE;
    }

    inline bool isHierarchyRepo(const QString &r) {
        return r == SLACK_OFICIAL || r.contains(SLACK_PATCHES) || r.contains(SLACK_TESTING);
    }

    inline bool isOfficialBase(const QString &r) { return r == SLACK_OFICIAL; }
    inline bool isPatchesRepo(const QString &r) { return r.contains(SLACK_PATCHES); }
    inline bool isTestingRepo(const QString &r) { return r.contains(SLACK_TESTING); }
    inline bool isExtraRepo(const QString &r) { return r.contains(SLACK_EXTRA); }
    inline bool isPastureRepo(const QString &r) { return r.contains(SLACK_PASTURE); }

    inline bool isOfficialSubBranch(const QString &r) {
        return isPatchesRepo(r) || isExtraRepo(r) || isTestingRepo(r) || isPastureRepo(r);
    }
}

#endif
