/**
 * @file KlassUtils.cpp
 * @brief Implementation of KlassUtils data-preparation helpers.
 */

#include <algorithm>

#include <KlassUtils.hpp>
#include <Mirrors.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

namespace KlassUtils {
    /**
     * @brief Orders SlackBuild repository names with the official SlackBuild repo first, then alphabetically.
     * @param a First repository name.
     * @param b Second repository name.
     * @return True if @p a should precede @p b.
     */
    static bool compareSlackBuildRepoNames(const QString &a, const QString &b) {
        if (a == SLACKBUILD_OFFICIAL && b != SLACKBUILD_OFFICIAL) return true;
        if (b == SLACKBUILD_OFFICIAL && a != SLACKBUILD_OFFICIAL) return false;
        return a.compare(b, Qt::CaseInsensitive) < 0;
    }

    /**
     * @brief Extracts a repository-name to mirror-URL map from loaded binary repositories.
     * @param repoMap Loaded binary repositories keyed by name.
     * @return Map of repository names to mirror URLs.
     */
    QMap<QString, QString> collectMirrorMap(const QMap<QString, RepoData> &repoMap) {
        QMap<QString, QString> mirrorMap;
        for (auto it = repoMap.cbegin(); it != repoMap.cend(); ++it)
            mirrorMap.insert(it.key(), it.value().mirrorUrl);
        return mirrorMap;
    }

    /**
     * @brief Determines which official sub-branches should be merged into the base Slackware tab.
     * @param sortedRepos Ordered list of binary repository names.
     * @param attachPatches True to merge Slackware-Patches into Slackware.
     * @param attachTesting True to merge Slackware-Testing into Slackware.
     * @return Set of repository names merged into SLACK_OFICIAL.
     */
    QSet<QString> buildMergedOfficialSet(const QStringList &sortedRepos, const bool attachPatches,
                                         const bool attachTesting) {
        QSet<QString> merged;
        for (const QString &repoName: sortedRepos) {
            if ((attachPatches && SlackUtils::isPatchesRepo(repoName)) ||
                (attachTesting && SlackUtils::isTestingRepo(repoName))) {
                merged.insert(repoName);
            }
        }
        return merged;
    }

    /**
     * @brief Collects normalized lowercase build tags from all active SlackBuild repositories.
     * @return Set of active SlackBuild tags prefixed with '_'.
     */
    QSet<QString> collectActiveSlackBuildTags() {
        QSet<QString> tags;
        if (const QString sbUrl = Mirrors::activeSlackBuild(); !sbUrl.isEmpty())
            tags.insert(SLACKBUILD_OFFICIAL_TAG.toLower());

        for (const auto &sbEntry: Mirrors::listActiveSlackBuilds()) {
            if (!sbEntry.tag.isEmpty()) {
                QString tag = sbEntry.tag.trimmed().toLower();
                if (!tag.startsWith(u'_'))
                    tag.prepend(u'_');
                tags.insert(tag);
            }
        }
        return tags;
    }

    /**
     * @brief Resolves installed orphan packages against repository tags, skipping packages owned by active SlackBuilds.
     * @param allOrphans Orphan packages detected locally.
     * @param repoMap Loaded binary repositories keyed by name.
     * @param activeSlackBuildTags Normalized lowercase build tags owned by active SlackBuild repos.
     * @return Shared list of resolved orphan PkgInfo copies.
     */
    std::shared_ptr<QList<PkgInfo> > resolveOrphanPackages(const QList<PkgInfo> &allOrphans,
                                                           const QMap<QString, RepoData> &repoMap,
                                                           const QSet<QString> &activeSlackBuildTags) {
        auto orphans = std::make_shared<QList<PkgInfo> >();
        if (allOrphans.isEmpty())
            return orphans;

        QSet<QString> orphanNames;
        orphanNames.reserve(allOrphans.size());
        for (const auto &inst: allOrphans)
            orphanNames.insert(inst.name);

        QHash<QString, QStringList> pkgNameToRepos;
        QSet<QString> candidateRepos;
        for (auto it = repoMap.cbegin(); it != repoMap.cend(); ++it) {
            const QString &repoName = it.key();
            for (const auto &pkg: it.value().packages) {
                if (orphanNames.contains(pkg.name)) {
                    pkgNameToRepos[pkg.name].append(repoName);
                    candidateRepos.insert(repoName);
                }
            }
        }

        QHash<QString, QSet<QString> > repoTagsCache;
        repoTagsCache.reserve(candidateRepos.size());
        for (const QString &repoName: std::as_const(candidateRepos)) {
            const auto &pkgs = repoMap.value(repoName).packages;
            QSet<QString> &tags = repoTagsCache[repoName];
            for (const auto &pkg: pkgs) {
                if (const QString tag = Utils::extractBuildTag(pkg.version); !tag.isEmpty())
                    tags.insert(tag);
            }
        }

        orphans->reserve(allOrphans.size());
        for (const auto &inst: allOrphans) {
            const QString installedTag = Utils::extractBuildTag(inst.version).toLower();
            if (!installedTag.isEmpty()) {
                const QString normalizedTag = installedTag.startsWith(u'_') ? installedTag : u'_' + installedTag;
                if (activeSlackBuildTags.contains(normalizedTag))
                    continue;
            }

            QString resolvedRepo;
            const QString originalTag = Utils::extractBuildTag(inst.version);

            for (const QStringList &repos = pkgNameToRepos.value(inst.name); const QString &rName: repos) {
                if (!originalTag.isEmpty()) {
                    if (repoTagsCache.value(rName).contains(originalTag)) {
                        resolvedRepo = rName;
                        break;
                    }
                } else if (SlackUtils::isOfficialRepo(rName)) {
                    resolvedRepo = rName;
                    break;
                }
            }

            PkgInfo extraPkg = inst;
            extraPkg.repoName = !resolvedRepo.isEmpty() ? resolvedRepo : SLACK_OTHERS;
            orphans->append(std::move(extraPkg));
        }

        return orphans;
    }

    /**
     * @brief Flattens all repository packages and resolved orphans into a single pointer list.
     * @param repoMap Loaded binary repositories keyed by name.
     * @param orphans Resolved orphan packages stored separately.
     * @return Contiguous list of non-owning PkgInfo pointers.
     */
    QList<const PkgInfo *> collectAllPackagePointers(const QMap<QString, RepoData> &repoMap,
                                                     const QList<PkgInfo> &orphans) {
        int totalCount = static_cast<int>(orphans.size());
        for (auto it = repoMap.cbegin(); it != repoMap.cend(); ++it)
            totalCount += static_cast<int>(it.value().packages.size());

        QList<const PkgInfo *> pointers;
        pointers.reserve(totalCount);

        for (auto it = repoMap.cbegin(); it != repoMap.cend(); ++it) {
            for (const auto &pkg: it.value().packages)
                pointers.append(&pkg);
        }

        for (const auto &pkg: orphans)
            pointers.append(&pkg);

        return pointers;
    }

    /**
     * @brief Builds a global name-to-instances lookup map across all binary packages.
     * @param allPackages Flat list of package pointers.
     * @return Hash mapping package base names to all matching PkgInfo instances.
     */
    QHash<QString, QList<const PkgInfo *> > buildGlobalByName(const QList<const PkgInfo *> &allPackages) {
        QHash<QString, QList<const PkgInfo *> > byName;
        byName.reserve(allPackages.size());
        for (const auto *pkg: allPackages)
            byName[pkg->name].append(pkg);
        return byName;
    }

    /**
     * @brief Flattens SlackBuild pointers and populates sorted repository names and mirror URLs.
     * @param sbMap Loaded SlackBuild repositories keyed by name.
     * @param outSortedSbRepos Output list of sorted SlackBuild repository names.
     * @param outSbMirrorMap Output map of SlackBuild repository names to mirror URLs.
     * @return Flat list of non-owning SlackBuildInfo pointers.
     */
    QList<const SlackBuildInfo *> collectSlackBuilds(const QMap<QString, SlackBuildRepoData> &sbMap,
                                                     QStringList &outSortedSbRepos,
                                                     QMap<QString, QString> &outSbMirrorMap) {
        int totalCount = 0;
        outSbMirrorMap.clear();
        for (auto it = sbMap.cbegin(); it != sbMap.cend(); ++it) {
            totalCount += static_cast<int>(it.value().slackBuilds.size());
            outSbMirrorMap.insert(it.key(), it.value().mirrorUrl);
        }

        QList<const SlackBuildInfo *> pointers;
        pointers.reserve(totalCount);
        for (auto it = sbMap.cbegin(); it != sbMap.cend(); ++it) {
            for (const auto &sb: it.value().slackBuilds)
                pointers.append(&sb);
        }

        outSortedSbRepos = sbMap.keys();
        std::ranges::sort(outSortedSbRepos, compareSlackBuildRepoNames);

        return pointers;
    }

    /**
     * @brief Buckets binary package pointers by their destination tab identifier.
     * @param allPackages Flat list of package pointers.
     * @param mergedIntoSlackware Official sub-branches redirected into SLACK_OFICIAL.
     * @return Hash mapping tab repo keys to their package pointers.
     */
    QHash<QString, QList<const PkgInfo *> > groupPackagesByTab(const QList<const PkgInfo *> &allPackages,
                                                               const QSet<QString> &mergedIntoSlackware) {
        QHash<QString, QList<const PkgInfo *> > byTab;
        for (const auto *p: allPackages) {
            const QString &targetTab = mergedIntoSlackware.contains(p->repoName) ? SLACK_OFICIAL : p->repoName;
            byTab[targetTab].append(p);
        }
        return byTab;
    }

    /**
     * @brief Builds the sorted row list for the "All Packages" tab, optionally merging SlackBuild rows.
     * @param allPackages Flat list of binary package pointers.
     * @param ruleStatuses Pre-resolved rule statuses map.
     * @param globalByName Global name-to-instances lookup map.
     * @param installedNames Set of locally installed package names.
     * @param sbMap Loaded SlackBuild repositories keyed by name.
     * @param includeSlackBuilds True to append SlackBuild rows to the combined list.
     * @param cancelFlag Optional atomic cancellation flag.
     * @return Sorted list of PackageRowData, or empty if cancelled.
     */
    QList<PackageRowData> buildAllPackagesRows(const QList<const PkgInfo *> &allPackages,
                                               const QHash<PkgKey, RuleSt> &ruleStatuses,
                                               const QHash<QString, QList<const PkgInfo *> > &globalByName,
                                               const QSet<QString> &installedNames,
                                               const QMap<QString, SlackBuildRepoData> &sbMap,
                                               const bool includeSlackBuilds,
                                               const std::atomic<bool> *cancelFlag) {
        QList<PackageRowData> allRows = RepositoryTab::buildTableRows(
            allPackages, ALL_REPOSITORIES, ruleStatuses, &globalByName, &installedNames, nullptr);

        if (!includeSlackBuilds)
            return allRows;

        for (auto it = sbMap.cbegin(); it != sbMap.cend(); ++it) {
            if (isCancelled(cancelFlag))
                return {};

            if (it.value().slackBuilds.isEmpty())
                continue;

            allRows.append(RepositoryTab::buildSlackBuildTableRows(it.value().slackBuilds, ruleStatuses, nullptr));
        }

        std::ranges::sort(allRows, compareRowByName);
        return allRows;
    }

    /**
     * @brief Prepares a QueuedTabData descriptor for a binary repository tab.
     * @param repoKey Internal repository identifier.
     * @param tabTitle Visible tab title.
     * @param hasCategories True if the repository exposes categories.
     * @param attachTestingEnabled True if testing attachment is active.
     * @param mirrorMap Active binary mirror URL map.
     * @param ruleStatuses Pre-resolved rule statuses map.
     * @param globalByName Global name-to-instances lookup map.
     * @param installedNames Set of locally installed package names.
     * @param tabPtrs Package pointers assigned to this tab (consumed and released).
     * @return Prepared QueuedTabData ready for enqueueing.
     */
    QueuedTabData prepareBinaryTabData(const QString &repoKey,
                                       const QString &tabTitle,
                                       const bool hasCategories,
                                       const bool attachTestingEnabled,
                                       const QMap<QString, QString> &mirrorMap,
                                       const QHash<PkgKey, RuleSt> &ruleStatuses,
                                       const QHash<QString, QList<const PkgInfo *> > &globalByName,
                                       const QSet<QString> &installedNames,
                                       QList<const PkgInfo *> tabPtrs) {
        QStringList sortedCats;
        QList<PackageRowData> rows = RepositoryTab::buildTableRows(
            tabPtrs, repoKey, ruleStatuses, &globalByName, &installedNames,
            hasCategories ? &sortedCats : nullptr);

        tabPtrs.clear();
        tabPtrs.squeeze();

        QueuedTabData tabData;
        tabData.repoKey = repoKey;
        tabData.tabTitle = tabTitle;
        tabData.hasCategories = hasCategories;
        tabData.attachTestingEnabled = attachTestingEnabled;
        tabData.mirrorMap = mirrorMap;
        tabData.ruleStatuses = ruleStatuses;
        tabData.rows = std::move(rows);
        tabData.sortedCategories = std::move(sortedCats);
        return tabData;
    }

    /**
     * @brief Prepares a QueuedTabData descriptor for a SlackBuild repository tab.
     * @param sbRepoName SlackBuild repository identifier and tab title.
     * @param sbData Loaded SlackBuild repository data.
     * @param sbMirrorMap Active SlackBuild mirror URL map.
     * @param ruleStatuses Pre-resolved rule statuses map.
     * @return Prepared QueuedTabData ready for enqueueing.
     */
    QueuedTabData prepareSlackBuildTabData(const QString &sbRepoName,
                                           const SlackBuildRepoData &sbData,
                                           const QMap<QString, QString> &sbMirrorMap,
                                           const QHash<PkgKey, RuleSt> &ruleStatuses) {
        QStringList sortedCats;
        QList<PackageRowData> rows = RepositoryTab::buildSlackBuildTableRows(
            sbData.slackBuilds, ruleStatuses, sbData.hasCategories ? &sortedCats : nullptr);

        QueuedTabData tabData;
        tabData.repoKey = sbRepoName;
        tabData.tabTitle = sbRepoName;
        tabData.hasCategories = sbData.hasCategories;
        tabData.attachTestingEnabled = false;
        tabData.isSlackBuild = true;
        tabData.mirrorMap = sbMirrorMap;
        tabData.ruleStatuses = ruleStatuses;
        tabData.rows = std::move(rows);
        tabData.sortedCategories = std::move(sortedCats);
        return tabData;
    }
}
