/**
 * @file RepositoryTabUtils.hpp
 * @brief Static helpers and constants for the RepositoryTab.
 */

#ifndef REPOSITORYTABUTILS_HPP
#define REPOSITORYTABUTILS_HPP

#include <Packages.hpp>
#include <SlackwareUtils.hpp>

/**
 * @namespace RepositoryTabUtils
 * @brief Utility functions and constants for managing repository tab items and hierarchy repositories.
 */
namespace RepositoryTabUtils {
    constexpr int PackageStatusRole = Qt::UserRole + 8;

    int compareVersionSegment(QStringView a, QStringView b);

    bool splitVerArchBuild(const QString &fullVer, QStringView &ver, QStringView &arch, QStringView &build);

    bool isVersionNewer(const QString &v1, const QString &v2);

    bool isTestingOnly(const QList<const PkgInfo *> &pkgList);

    int repoPriority(const QString &repo, bool attachTesting, bool rowIsTestingOnly);

    bool computeHasUpdate(const QList<const PkgInfo*> &pkgList, bool attachTesting);
}

#endif
