/**
 * @file RepositoryTabUtils.cpp
 * @brief Implementation of static helpers for the RepositoryTab.
 */

#include <QVersionNumber>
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
     * @brief Returns true when every entry in @p pkgList originates from a testing repository.
     * @param pkgList Candidate package list for a table row.
     * @return True if non-empty and all entries belong to testing.
     */
    bool isTestingOnly(const QList<const PkgInfo *> &pkgList) {
        if (pkgList.isEmpty())
            return false;

        for (const auto *p: pkgList) {
            if (!SlackUtils::isTestingRepo(p->repoName))
                return false;
        }
        return true;
    }

    /**
     * @brief Evaluates repository precedence priority based on testing status and attachment rules.
     * @param repo Repository identifier to test.
     * @param attachTesting Whether testing repository is attached to official repository.
     * @param rowIsTestingOnly Whether all row options belong exclusively to testing.
     * @return Integer priority rating (higher is prioritized).
     */
    int repoPriority(const QString &repo, const bool attachTesting, const bool rowIsTestingOnly) {
        if ((attachTesting || rowIsTestingOnly) && SlackUtils::isTestingRepo(repo))
            return 3;
        if (SlackUtils::isPatchesRepo(repo))
            return 2;
        if (SlackUtils::isOfficialBase(repo))
            return 1;
        return 0;
    }

    /**
     * @brief Determines whether an upgrade or replacement is available for a package list.
     * @param pkgList Candidate package pointer list for a given row.
     * @param attachTesting Whether testing repository is attached to official repository.
     * @return True if a newer version or higher-priority package is available, false otherwise.
     */
    bool computeHasUpdate(const QList<const PkgInfo *> &pkgList, const bool attachTesting) {
        if (pkgList.size() <= 1)
            return false;

        const bool rowIsTestingOnly = isTestingOnly(pkgList);

        const PkgInfo *installedCandidate = nullptr;
        for (const auto *p: pkgList) {
            if (p->isInstalled) {
                installedCandidate = p;
                break;
            }
        }

        const PkgInfo *bestAvailable = nullptr;
        int maxPriority = -1;

        for (const auto *p: pkgList) {
            if (p->isInstalled)
                continue;

            if (SlackUtils::isTestingRepo(p->repoName) && !attachTesting && !rowIsTestingOnly)
                continue;

            if (const int priority = repoPriority(p->repoName, attachTesting, rowIsTestingOnly);
                priority > maxPriority) {
                maxPriority = priority;
                bestAvailable = p;
            } else if (priority == maxPriority && bestAvailable) {
                if (isVersionNewer(p->version, bestAvailable->version))
                    bestAvailable = p;
            }
        }

        if (installedCandidate && bestAvailable) {
            const int installedPriority = repoPriority(installedCandidate->repoName, attachTesting, rowIsTestingOnly);
            if (maxPriority > installedPriority)
                return true;

            if (maxPriority == installedPriority) {
                if (bestAvailable->version != installedCandidate->version &&
                    isVersionNewer(bestAvailable->version, installedCandidate->version)) {
                    return true;
                }
            }
        }

        return false;
    }
}
