/**
 * @file SlackwareUtils.hpp
 * @brief Global constants and system paths for the Klass Package Manager.
 */

#ifndef SLACKWARE_DEFINES_HPP
#define SLACKWARE_DEFINES_HPP

#include <QColor>
#include <QStandardPaths>

// Locals
inline const auto KLASS_DATABASE = QStringLiteral("/var/lib/klass/database/");
inline const auto KLASS_PACKAGES = QStringLiteral("/var/lib/klass/packages/");
inline const auto KLASS_SLACKBUILDS_DB = QStringLiteral("/var/lib/klass/slackbuilds_database/");
inline const auto KLASS_SLACKBUILDS = QStringLiteral("/var/lib/klass/slackbuilds/");
inline const auto SLACK_PACKAGES = QStringLiteral("/var/lib/pkgtools/packages/");
inline const auto SLACKPKG_MIRRORS = QStringLiteral("/etc/slackpkg/mirrors");
inline const auto CONFIG_PATH = QStringLiteral("/etc/klass/klass.conf");
inline const auto HOME_CONFIG = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
inline const auto HOME_CACHE = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
inline const auto LOCAL_CACHE = HOME_CACHE + QStringLiteral("/klass/readmes");
inline const auto AUTOSTART_CONFIG = HOME_CONFIG + QStringLiteral("/autostart");
inline const auto DESKTOP_FILE = QStringLiteral("klass.desktop");

// Repositories
inline const auto SLACK_OFICIAL = QStringLiteral("Slackware");
inline const auto SLACK_PATCHES = QStringLiteral("Slackware-Patches");
inline const auto SLACK_PASTURE = QStringLiteral("Slackware-Pasture");
inline const auto SLACK_TESTING = QStringLiteral("Slackware-Testing");
inline const auto SLACK_EXTRA = QStringLiteral("Slackware-Extra");
inline const auto SLACKBUILD_OFFICIAL = QStringLiteral("SlackBuild");
inline const auto SLACKBUILD_OFFICIAL_TAG = QStringLiteral("_SBo");
inline const auto SLACK_OTHERS = QStringLiteral("Uncategorized");
inline const auto ALL_REPOSITORIES = QStringLiteral("Multiple");
inline const auto OFFICIAL_REPOSITORIES = QStringLiteral("Official");

// Colors
inline constexpr auto COLOR_PURPLE = QColor(134, 67, 194);
inline constexpr auto COLOR_BLUE = QColor(61, 174, 233);
inline constexpr auto COLOR_GREEN = QColor(46, 204, 113);
inline constexpr auto COLOR_YELLOW = QColor(253, 188, 75);
inline constexpr auto COLOR_ORANGE = QColor(246, 116, 0);
inline constexpr auto COLOR_RED = QColor(218, 68, 83);

/**
 * @namespace SlackUtils
 * @brief Utility helpers for identifying and building Slackware repository lists.
 */
namespace SlackUtils {
    /**
     * @struct BranchTarget
     * @brief Associates an official sub-branch config key with its enabled state and folder name.
     */
    struct BranchTarget {
        QString key;
        bool enabled;
        QString dirName;
    };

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

    QStringList officialRepos(bool pasture, bool testing, bool extra);

    QStringList activeOfficialBranches(bool pasture, bool testing, bool extra, bool patchesFirst = false);

    QString branchUrl(const QString &baseUrl, const QString &branchName);

    std::array<BranchTarget, 3> officialBranchTargets(bool pasture, bool testing, bool extra);

    void sortRepositoryNames(QStringList &repos);
}

#endif
