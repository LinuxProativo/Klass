/**
 * @file HelperProtocol.hpp
 * @brief IPC protocol definitions and prefix helpers for Client <-> Root Helper communication.
 */

#ifndef HELPERPROTOCOL_HPP
#define HELPERPROTOCOL_HPP

#include <QString>

/**
 * @namespace Protocol
 * @brief Defines framing tokens, commands, responses, and parsing helpers for the privileged helper socket.
 */
namespace Protocol {
    /// Local abstract socket name used to connect to the privileged helper daemon.
    inline const auto SOCKET_PATH = QStringLiteral("klass_helper_socket");

    /// Record separator character framing individual messages over the local socket stream.
    inline constexpr char SEP = '\x1E';

    /// Prefix for raw PTY output chunks streamed from running commands.
    inline const auto TASK = QByteArrayLiteral("TASK:");
    /// Prefix for high-level status/progress output lines sent to the terminal dialog.
    inline const auto OUTPUT = QByteArrayLiteral("OUT:");
    /// Prefix for diagnostic log messages emitted by the helper.
    inline const auto LOG = QByteArrayLiteral("LOG:");
    /// Prefix for error messages emitted by the helper or task manager.
    inline const auto ERROR = QByteArrayLiteral("ERR:");
    /// Prefix for user keyboard input forwarded from the terminal UI to the PTY.
    inline const auto INPUT = QByteArrayLiteral("INPUT:");

    /// Command requesting immediate SIGINT cancellation of the active PTY command.
    inline const auto CANCEL = QByteArrayLiteral("CANCEL");
    /// Command requesting graceful shutdown of the helper daemon.
    inline const auto QUIT = QByteArrayLiteral("QUIT");
    /// Command requesting cancellation of ongoing downloads or database/transaction loops.
    inline const auto CANCEL_OPERATION = QByteArrayLiteral("CANCEL_OPERATION");
    /// Command to start synchronizing repository databases and ChangeLogs from scratch.
    inline const auto UPDATE = QByteArrayLiteral("UPDATE");
    /// Command to resume synchronizing repository databases skipping already completed repositories.
    inline const auto UPDATE_RESUME = QByteArrayLiteral("UPDATE_RESUME");
    /// Command prefix to set the active official Slackware mirror URL.
    inline const auto SET_MIRROR = QByteArrayLiteral("SETMIRROR:");
    /// Command prefix to enable one or more third-party repositories.
    inline const auto ENABLE_REPOS = QByteArrayLiteral("ENABLEREPOS:");
    /// Command prefix to disable and purge one or more third-party repositories.
    inline const auto DISABLE_REPOS = QByteArrayLiteral("DISABLEREPOS:");
    /// Command prefix to set the official SlackBuild repository URL.
    inline const auto SET_SLACKBUILD_MIRROR = QByteArrayLiteral("SETSBMIRROR:");
    /// Command prefix to enable one or more third-party SlackBuild repositories.
    inline const auto ENABLE_SLACKBUILD_REPOS = QByteArrayLiteral("ENABLESBREPOS:");
    /// Command prefix to disable and purge one or more third-party SlackBuild repositories.
    inline const auto DISABLE_SLACKBUILD_REPOS = QByteArrayLiteral("DISABLESBREPOS:");
    /// Command prefix to toggle official Slackware sub-branches (pasture, testing, extra).
    inline const auto SET_OFFICIAL_BRANCHES = QByteArrayLiteral("SETOFFICIALBRANCHES:");
    /// Command prefix to save signature and checksum verification rules for a repository.
    inline const auto SET_REPO_VERIFICATION = QByteArrayLiteral("SETREPOVERIFICATION:");
    /// Command prefix to atomically remove and append exception/priority rules in a single batch.
    inline const auto APPLY_RULES = QByteArrayLiteral("APPLYRULES:");
    /// Command prefix to append a single exception or priority rule.
    inline const auto ADD_RULE = QByteArrayLiteral("ADDRULE:");
    /// Command prefix to remove one or more exception or priority rules.
    inline const auto DEL_RULES = QByteArrayLiteral("DELRULES:");
    /// Command prefix to replace an existing exception or priority rule.
    inline const auto EDIT_RULE = QByteArrayLiteral("EDITRULE:");
    /// Command prefix to execute a package install/update/reinstall/remove transaction.
    inline const auto TRANSACTION = QByteArrayLiteral("TRANSACTION:");
    /// Command prefix to persist administrative settings in /etc/klass/klass.conf.
    inline const auto SET_ADMIN_CONFIG = QByteArrayLiteral("SETADMINCONFIG:");
    /// Command prefix to apply resolution actions (.new overwrite/remove) on /etc config files.
    inline const auto RESOLVE_NEW_CONFIG = QByteArrayLiteral("RESOLVENEWCONFIG:");
    /// Command prefix to read protected /etc configuration files as root for diff inspection.
    inline const auto READ_CONFIG_FILES = QByteArrayLiteral("READ_CONFIG_FILES:");

    /// Event emitted when the database update process completes successfully.
    inline const auto UPDATE_DONE = QByteArrayLiteral("UPDATE_DONE");
    /// Event emitted when the database update fails due to network, index, or verification error.
    inline const auto UPDATE_FAILED = QByteArrayLiteral("UPDATE_FAILED:");
    /// Event emitted when the database update is cancelled by the user.
    inline const auto UPDATE_CANCELLED = QByteArrayLiteral("UPDATE_CANCELLED");
    /// Event emitted after rules are added, edited, or removed.
    inline const auto UPDATE_RULES = QByteArrayLiteral("UPDATE_RULES");
    /// Event emitted when the active official mirror has been updated.
    inline const auto MIRROR_UPDATED = QByteArrayLiteral("MIRROR_UPDATED");
    /// Event emitted when third-party repositories have been enabled.
    inline const auto REPOS_ENABLED = QByteArrayLiteral("REPOS_ENABLED");
    /// Event emitted when third-party repositories have been disabled.
    inline const auto REPOS_DISABLED = QByteArrayLiteral("REPOS_DISABLED");
    /// Event emitted when the official SlackBuild repository URL has been updated.
    inline const auto SLACKBUILD_MIRROR_UPDATED = QByteArrayLiteral("SB_MIRROR_UPDATED");
    /// Event emitted when third-party SlackBuild repositories have been enabled.
    inline const auto SLACKBUILD_REPOS_ENABLED = QByteArrayLiteral("SB_REPOS_ENABLED");
    /// Event emitted when third-party SlackBuild repositories have been disabled.
    inline const auto SLACKBUILD_REPOS_DISABLED = QByteArrayLiteral("SB_REPOS_DISABLED");
    /// Event emitted when official branch toggles have been persisted.
    inline const auto OFFICIAL_BRANCHES_UPDATED = QByteArrayLiteral("OFFICIAL_BRANCHES_UPDATED");
    /// Event emitted when per-repository verification settings have been saved.
    inline const auto REPO_VERIFICATION_SAVED = QByteArrayLiteral("REPO_VERIFICATION_SAVED");
    /// Event emitted when administrative configuration has been saved.
    inline const auto ADMIN_CONFIG_SAVED = QByteArrayLiteral("ADMIN_CONFIG_SAVED");
    /// Event emitted when a package transaction finishes successfully.
    inline const auto TRANSACTION_DONE = QByteArrayLiteral("TRANSACTION_DONE");
    /// Event emitted when a package transaction fails due to download or verification error.
    inline const auto TRANSACTION_FAILED = QByteArrayLiteral("TRANSACTION_FAILED:");
    /// Event emitted when a package transaction is cancelled by the user.
    inline const auto TRANSACTION_CANCELLED = QByteArrayLiteral("TRANSACTION_CANCELLED");
    /// Event emitted to prompt a user verification alert: VERIFY_ALERT:<type>|<repo>|<detail>.
    inline const auto VERIFY_ALERT = QByteArrayLiteral("VERIFY_ALERT:");
    /// Event emitted when .new configuration file resolution completes.
    inline const auto RESOLVE_NEW_CONFIG_DONE = QByteArrayLiteral("RESOLVE_NEW_CONFIG_DONE");
    /// Response prefix carrying Base64-encoded old/new config contents read as root.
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

#endif
