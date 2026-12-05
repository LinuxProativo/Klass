/**
 * @file RepositoryTabUtils.hpp
 * @brief Static helpers and constants for the RepositoryTab.
 */

#ifndef REPOSITORYTABUTILS_HPP
#define REPOSITORYTABUTILS_HPP

#include <QString>

#include <Packages.hpp>
#include <SlackwareDefines.hpp>

/**
 * @namespace RepositoryTabUtils
 * @brief Utility functions and constants for managing repository tab items and hierarchy repositories.
 */
namespace RepositoryTabUtils {
    constexpr int PackageStatusRole = Qt::UserRole + 8;

    inline bool isHierarchyRepo(const QString &r) {
        return r.compare(SLACK_OFICIAL) == 0 || r.contains(SLACK_PATCHES) || r.contains(SLACK_TESTING);
    }

    int compareVersionSegment(QStringView a, QStringView b);

    bool splitVerArchBuild(const QString &fullVer, QStringView &ver, QStringView &arch, QStringView &build);

    bool isVersionNewer(const QString &v1, const QString &v2);

    int repoPriority(const QString &repo, bool attachTesting, bool rowIsTestingOnly);

    bool computeHasUpdate(const QList<const PkgInfo*> &pkgList, bool attachTesting);
}

#endif
