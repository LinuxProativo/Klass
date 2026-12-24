/**
 * @file SlackBuilds.hpp
 * @brief Public structures and utilities for parsing, loading, and querying SlackBuild repositories.
 */

#ifndef SLACKBUILDS_HPP
#define SLACKBUILDS_HPP

#include <QList>
#include <QMap>
#include <QStringView>

#include <atomic>

/**
 * @struct SlackBuildInfo
 * @brief Holds metadata parsed from a SLACKBUILDS.TXT index entry.
 */
struct SlackBuildInfo {
    bool isInstalled = false;
    QString name{};
    QString version{};
    QString installedVersion{};
    QString description{};
    QString shortDesc{};
    QString location{};
    QString category{};
    QString files{};
    QString download{};
    QString downloadX86_64{};
    QString md5sum{};
    QString md5sumX86_64{};
    QString required{};
    QString repoName{};
};

/**
 * @struct SlackBuildRepoData
 * @brief Stores configuration data and SlackBuild entries for a SlackBuild repository.
 */
struct SlackBuildRepoData {
    bool hasCategories = false;
    QString mirrorUrl{};
    QString tag{};
    QList<SlackBuildInfo> slackBuilds{};
};

/**
 * @namespace SlackBuilds
 * @brief Reusable utilities for SlackBuild index parsing, repository loading, and lookup.
 */
namespace SlackBuilds {
    QStringView extractUpstreamVersion(const QString &fullVer);

    QString extractCategory(const QString &location);

    QList<SlackBuildInfo> parseChunk(const char *data, qsizetype start, qsizetype end,
                                     const QString &repoName, const QString &expectedTag,
                                     const QHash<QString, QString> &localPkgVersions,
                                     const QSet<QString> &packagesFoundInRepos,
                                     bool &outHasCats, const std::atomic<bool> *cancel = nullptr);

    void parseRepo(const QString &repoPath, const QString &repoName, const QString &expectedTag,
                   const QHash<QString, QString> &localPkgVersions,
                   const QSet<QString> &packagesFoundInRepos,
                   QList<SlackBuildInfo> &sbList, bool &outHasCats,
                   const std::atomic<bool> *cancel = nullptr);

    QMap<QString, SlackBuildRepoData> loadAll(const QHash<QString, QString> &localPkgVersions,
                                              const QSet<QString> &packagesFoundInRepos,
                                              const std::atomic<bool> *cancel = nullptr);

    SlackBuildInfo findInfo(const QMap<QString, SlackBuildRepoData> &cache,
                            const QString &repo, const QString &name, const QString &version);
}

#endif