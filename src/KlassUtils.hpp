/**
 * @file KlassUtils.hpp
 * @brief Helper structures and pure data-preparation utilities used by Klass.
 */

#ifndef KLASSUTILS_HPP
#define KLASSUTILS_HPP

#include <atomic>
#include <memory>

#include <Packages.hpp>
#include <RepositoryTab.hpp>
#include <RulesManager.hpp>

/**
 * @struct QueuedTabData
 * @brief Holds pre-built rows and metadata for a repository tab waiting for sequential insertion.
 */
struct QueuedTabData {
    QString repoKey{};
    QString tabTitle{};
    bool hasCategories{false};
    bool attachTestingEnabled{false};
    bool isSlackBuild{false};
    QMap<QString, QString> mirrorMap{};
    QHash<PkgKey, RuleSt> ruleStatuses{};
    QList<PackageRowData> rows{};
    QStringList sortedCategories{};
};

/**
 * @namespace KlassUtils
 * @brief Pure, thread-safe helper functions for preparing repository tabs and package indexes for Klass.
 */
namespace KlassUtils {
    static bool compareRowByName(const PackageRowData &a, const PackageRowData &b) {
        return QString::compare(a.name, b.name, Qt::CaseSensitive) < 0;
    }

    inline bool isCancelled(const std::atomic<bool> *cancelFlag) {
        return cancelFlag && cancelFlag->load(std::memory_order_relaxed);
    }

    QMap<QString, QString> collectMirrorMap(const QMap<QString, RepoData> &repoMap);

    QSet<QString> buildMergedOfficialSet(const QStringList &sortedRepos, bool attachPatches, bool attachTesting);

    QSet<QString> collectActiveSlackBuildTags();

    std::shared_ptr<QList<PkgInfo> > resolveOrphanPackages(const QList<PkgInfo> &allOrphans,
                                                           const QMap<QString, RepoData> &repoMap,
                                                           const QSet<QString> &activeSlackBuildTags);

    QList<const PkgInfo *> collectAllPackagePointers(const QMap<QString, RepoData> &repoMap,
                                                     const QList<PkgInfo> &orphans);

    QHash<QString, QList<const PkgInfo *> > buildGlobalByName(const QList<const PkgInfo *> &allPackages);

    QList<const SlackBuildInfo *> collectSlackBuilds(const QMap<QString, SlackBuildRepoData> &sbMap,
                                                     QStringList &outSortedSbRepos,
                                                     QMap<QString, QString> &outSbMirrorMap);

    QHash<QString, QList<const PkgInfo *> > groupPackagesByTab(const QList<const PkgInfo *> &allPackages,
                                                               const QSet<QString> &mergedIntoSlackware);

    QList<PackageRowData> buildAllPackagesRows(const QList<const PkgInfo *> &allPackages,
                                               const QHash<PkgKey, RuleSt> &ruleStatuses,
                                               const QHash<QString, QList<const PkgInfo *> > &globalByName,
                                               const QSet<QString> &installedNames,
                                               const QMap<QString, SlackBuildRepoData> &sbMap,
                                               bool includeSlackBuilds, const std::atomic<bool> *cancelFlag);

    QueuedTabData prepareBinaryTabData(const QString &repoKey, const QString &tabTitle, bool hasCategories,
                                       bool attachTestingEnabled, const QMap<QString, QString> &mirrorMap,
                                       const QHash<PkgKey, RuleSt> &ruleStatuses,
                                       const QHash<QString, QList<const PkgInfo *> > &globalByName,
                                       const QSet<QString> &installedNames, QList<const PkgInfo *> tabPtrs);

    QueuedTabData prepareSlackBuildTabData(const QString &sbRepoName, const SlackBuildRepoData &sbData,
                                           const QMap<QString, QString> &sbMirrorMap,
                                           const QHash<PkgKey, RuleSt> &ruleStatuses);
}

#endif
