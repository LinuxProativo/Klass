/**
 * @file SlackwareUtils.cpp
 * @brief Implementation of Slackware repository utility functions.
 */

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
        QStringList repos{SLACK_OFICIAL, SLACK_PATCHES};
        if (pasture)
            repos.append(SLACK_PASTURE);
        if (extra)
            repos.append(SLACK_EXTRA);
        if (testing)
            repos.append(SLACK_TESTING);
        return repos;
    }
}
