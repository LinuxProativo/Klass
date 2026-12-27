/**
 * @file RepositoryTabUtils.cpp
 * @brief Implementation of static helpers for the RepositoryTab.
 */

#include <RepositoryTabUtils.hpp>

namespace RepositoryTabUtils {
    /**
     * @brief Compares two version or build strings token-by-token (numeric segments numerically, text segments lexically).
     * @param a First version/build string view.
     * @param b Second version/build string view.
     * @return 1 if a > b, -1 if a < b, or 0 if equivalent.
     */
    int compareVersionSegment(const QStringView a, const QStringView b) {
        qsizetype i = 0;
        qsizetype j = 0;
        const qsizetype lenA = a.size();
        const qsizetype lenB = b.size();

        while (i < lenA && j < lenB) {
            while (i < lenA && !a.at(i).isLetterOrNumber())
                ++i;
            while (j < lenB && !b.at(j).isLetterOrNumber())
                ++j;

            if (i >= lenA || j >= lenB)
                break;

            const bool isNumA = a.at(i).isDigit();
            const bool isNumB = b.at(j).isDigit();

            if (isNumA != isNumB)
                return isNumA ? 1 : -1;

            const qsizetype startA = i;
            const qsizetype startB = j;
            while (i < lenA && (isNumA ? a.at(i).isDigit() : a.at(i).isLetter()))
                ++i;
            while (j < lenB && (isNumB ? b.at(j).isDigit() : b.at(j).isLetter()))
                ++j;

            const QStringView segA = a.mid(startA, i - startA);
            const QStringView segB = b.mid(startB, j - startB);

            if (isNumA) {
                qsizetype nzA = 0;
                while (nzA < segA.size() && segA.at(nzA) == u'0')
                    ++nzA;
                qsizetype nzB = 0;
                while (nzB < segB.size() && segB.at(nzB) == u'0')
                    ++nzB;

                const QStringView numA = segA.mid(nzA);
                const QStringView numB = segB.mid(nzB);

                if (numA.size() != numB.size())
                    return numA.size() > numB.size() ? 1 : -1;

                if (const int cmp = numA.compare(numB); cmp != 0)
                    return cmp > 0 ? 1 : -1;
            } else {
                if (const int cmp = segA.compare(segB); cmp != 0)
                    return cmp > 0 ? 1 : -1;
            }
        }

        while (i < lenA && !a.at(i).isLetterOrNumber())
            ++i;
        while (j < lenB && !b.at(j).isLetterOrNumber())
            ++j;

        if (i == lenA && j == lenB)
            return 0;

        return i < lenA ? 1 : -1;
    }

    /**
     * @brief Splits a Slackware full version string ("version-arch-build") into its three components.
     * @param fullVer Full version string to parse.
     * @param ver Output view receiving the upstream package version.
     * @param arch Output view receiving the package architecture.
     * @param build Output view receiving the build number and tag.
     * @return True if all three components were extracted, false otherwise.
     */
    bool splitVerArchBuild(const QString &fullVer, QStringView &ver, QStringView &arch, QStringView &build) {
        const QStringView view(fullVer);
        const qsizetype lastDash = view.lastIndexOf(u'-');
        const qsizetype archDash = lastDash > 0 ? view.lastIndexOf(u'-', lastDash - 1) : -1;

        if (lastDash > 0 && archDash > 0) {
            ver = view.left(archDash);
            arch = view.mid(archDash + 1, lastDash - archDash - 1);
            build = view.mid(lastDash + 1);
            return true;
        }
        return false;
    }

    /**
     * @brief Compares two version strings to determine whether the first is newer than the second.
     * @param v1 The candidate version string.
     * @param v2 The baseline version string.
     * @return True if v1 is newer than v2, false otherwise.
     */
    bool isVersionNewer(const QString &v1, const QString &v2) {
        QStringView ver1, arch1, build1; //NOLINT
        QStringView ver2, arch2, build2; //NOLINT

        if (splitVerArchBuild(v1, ver1, arch1, build1) &&
            splitVerArchBuild(v2, ver2, arch2, build2)) {
            if (const int verCmp = compareVersionSegment(ver1, ver2); verCmp != 0)
                return verCmp > 0;

            if (const int buildCmp = compareVersionSegment(build1, build2); buildCmp != 0)
                return buildCmp > 0;

            return arch1 > arch2;
        }

        return compareVersionSegment(v1, v2) > 0;
    }

    /**
     * @brief Evaluates repository precedence priority across the official hierarchy (Testing > Patches > Slackware > Third-party).
     * @param repo Repository identifier to test.
     * @return Integer priority rating (higher is prioritized).
     */
    int repoPriority(const QString &repo) {
        if (SlackUtils::isTestingRepo(repo))
            return 3;
        if (SlackUtils::isPatchesRepo(repo))
            return 2;
        if (SlackUtils::isOfficialBase(repo))
            return 1;
        return 0;
    }

    /**
     * @brief Determines whether an upgrade or replacement is available for a package list,
     *        consulting globalByName across the entire official hierarchy (Slackware/Patches/Testing).
     * @param pkgList Candidate package pointer list for a given row.
     * @param globalByName Optional global lookup map for resolving unmerged official hierarchy updates.
     * @param installedNames Optional set of all package names installed on the system.
     * @return True if a newer version or higher-priority package is available, false otherwise.
     */
    bool computeHasUpdate(const QList<const PkgInfo *> &pkgList,
                          const QHash<QString, QList<const PkgInfo *> > *globalByName,
                          const QSet<QString> *installedNames) {
        if (pkgList.isEmpty())
            return false;

        const QString &pkgName = pkgList.first()->name;

        if (installedNames && !installedNames->contains(pkgName))
            return false;

        bool hasHierarchy = false;
        for (const auto *p: pkgList) {
            if (SlackUtils::isHierarchyRepo(p->repoName)) {
                hasHierarchy = true;
                break;
            }
        }

        QList<const PkgInfo *> allCandidates = pkgList;
        if (hasHierarchy && globalByName) {
            if (const auto it = globalByName->constFind(pkgName); it != globalByName->constEnd()) {
                for (const auto *p: it.value()) {
                    if (SlackUtils::isHierarchyRepo(p->repoName) && !allCandidates.contains(p))
                        allCandidates.append(p);
                }
            }
        }

        if (allCandidates.size() <= 1)
            return false;

        const PkgInfo *installedCandidate = nullptr;
        for (const auto *p: allCandidates) {
            if (p->isInstalled) {
                installedCandidate = p;
                break;
            }
        }

        if (!installedCandidate)
            return false;

        const PkgInfo *bestAvailable = nullptr;
        int maxPriority = -1;

        for (const auto *p: allCandidates) {
            if (p->isInstalled)
                continue;

            const int priority = repoPriority(p->repoName);
            if (priority > maxPriority) {
                maxPriority = priority;
                bestAvailable = p;
            } else if (priority == maxPriority && bestAvailable) {
                if (isVersionNewer(p->version, bestAvailable->version))
                    bestAvailable = p;
            }
        }

        if (!bestAvailable)
            return false;

        const int installedPriority = repoPriority(installedCandidate->repoName);
        if (maxPriority > installedPriority)
            return true;

        if (maxPriority == installedPriority) {
            return bestAvailable->version != installedCandidate->version &&
                   isVersionNewer(bestAvailable->version, installedCandidate->version);
        }

        return false;
    }
}
