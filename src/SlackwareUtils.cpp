/**
 * @file SlackwareUtils.cpp
 * @brief Implementation of Slackware repository utility functions.
 */

#include <array>
#include <utility>

#include <SlackwareUtils.hpp>

/**
 * @namespace SlackUtils
 * @brief Utility helpers for identifying and building Slackware repository lists.
 */
namespace SlackUtils {
    /**
     * @brief Returns the list of enabled official Slackware repository names.
     * @param pasture True if the Pasture branch is enabled.
     * @param testing True if the Testing branch is enabled.
     * @param extra True if the Extra branch is enabled.
     * @return Ordered list of enabled official repository identifiers.
     */
    QStringList officialRepos(const bool pasture, const bool testing, const bool extra) {
        return activeOfficialBranches(pasture, testing, extra, false);
    }

    /**
     * @brief Builds the list of official repositories including optional branches without branching logic.
     * @param pasture True if Pasture is enabled.
     * @param testing True if Testing is enabled.
     * @param extra True if Extra is enabled.
     * @param patchesFirst When true, places Patches ahead of official base (for search order preference).
     * @return Formatted list of official repository identifiers.
     */
    QStringList activeOfficialBranches(const bool pasture, const bool testing, const bool extra,
                                       const bool patchesFirst) {
        QStringList list;
        list.reserve(5);

        if (patchesFirst) {
            list << SLACK_PATCHES << SLACK_OFICIAL;
        } else {
            list << SLACK_OFICIAL << SLACK_PATCHES;
        }

        const std::array<std::pair<bool, const QString *>, 3> optionalBranches = {{
            {extra,   &SLACK_EXTRA},
            {testing, &SLACK_TESTING},
            {pasture, &SLACK_PASTURE}
        }};

        for (const auto &[enabled, repo]: optionalBranches) {
            while (enabled && list.size() < 5) {
                list.append(*repo);
                break;
            }
        }

        return list;
    }

    /**
     * @brief Resolves the target branch URL by appending the corresponding branch subfolder.
     * @param baseUrl Base official mirror URL.
     * @param branchName Identifier of the branch repository.
     * @return Resolved branch URL with trailing slash.
     */
    QString branchUrl(const QString &baseUrl, const QString &branchName) {
        if (isOfficialBase(branchName))
            return baseUrl;

        struct BranchMapping {
            const QString &name;
            QStringView subfolder;
        };

        static constexpr std::array<BranchMapping, 4> branchTable = {{
            {SLACK_PATCHES, u"patches/"},
            {SLACK_EXTRA,   u"extra/"},
            {SLACK_TESTING, u"testing/"},
            {SLACK_PASTURE, u"pasture/"}
        }};

        for (const auto &[name, subfolder]: branchTable) {
            if (branchName == name) {
                QString res = baseUrl;
                if (!res.endsWith(u'/'))
                    res += u'/';
                res += subfolder;
                return res;
            }
        }

        return baseUrl;
    }

    /**
     * @brief Maps official sub-branch flags to their configuration keys and directory identifiers.
     * @param pasture True if Pasture is enabled.
     * @param testing True if Testing is enabled.
     * @param extra True if Extra is enabled.
     * @return Array of BranchTarget structs holding key name, enabled flag, and database subfolder.
     */
    std::array<BranchTarget, 3> officialBranchTargets(const bool pasture, const bool testing, const bool extra) {
        return {{
            {QStringLiteral("OFFICIAL_PASTURE"), pasture, SLACK_PASTURE},
            {QStringLiteral("OFFICIAL_TESTING"), testing, SLACK_TESTING},
            {QStringLiteral("OFFICIAL_EXTRA"),   extra,   SLACK_EXTRA}
        }};
    }

    /**
     * @brief Canonical sorting of repository names (Official hierarchy first, third-party repos alphabetically after).
     * @param repos Repository name list to be sorted in-place.
     */
    void sortRepositoryNames(QStringList &repos) {
        auto repoRank = [](const QString &repo) -> int {
            if (repo == SLACK_OFICIAL) return 0;
            if (repo == SLACK_PATCHES) return 1;
            if (repo == SLACK_TESTING) return 2;
            if (repo == SLACK_PASTURE) return 3;
            if (repo == SLACK_EXTRA)   return 4;
            return 5;
        };

        std::ranges::sort(repos, [&](const QString &a, const QString &b) {
            const int rankA = repoRank(a);
            const int rankB = repoRank(b);
            if (rankA != rankB)
                return rankA < rankB;
            return a.compare(b, Qt::CaseInsensitive) < 0;
        });
    }
}
