/**
 * @file Packages.hpp
 * @brief Header for managing system packages, repository index parsing, and metadata retrieval.
 */

#ifndef PACKAGES_HPP
#define PACKAGES_HPP

#include <QHash>
#include <QList>
#include <QMap>
#include <QObject>
#include <QSet>

#include <atomic>

/**
 * @struct PkgInfo
 * @brief Holds metadata for a package available in remote repositories or installed locally.
 */
struct PkgInfo {
    bool isInstalled = false;
    QString name{};
    QString version{};
    QString description{};
    QString detailedDesc{};
    QString category{};
    QString compressedSize{};
    QString uncompressedSize{};
    QString required{};
    QString conflicts{};
    QString suggests{};
    QString repoName{};
};

/**
 * @struct RepoData
 * @brief Stores configuration data and package information for a repository.
 */
struct RepoData {
    bool hasCategories = false;
    QString mirrorUrl{};
    QList<PkgInfo> packages{};
};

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
    QList<SlackBuildInfo> slackBuilds{};
};

/**
 * @struct ChecksumEntry
 * @brief Holds the resolved MD5 checksum and the original relative path parsed from CHECKSUMS.md5.
 */
struct ChecksumEntry {
    QString md5{};
    QString relativePath{};
};

/**
 * @enum FileFormat
 * @brief Identifies the file extension category to search for in checksum caches.
 */
enum class FileFormat {
    Package,
    Asc
};

/**
 * @class Packages
 * @brief Utility manager for scanning, parsing, and listing software packages in the Klass system.
 */
class Packages : public QObject {
    Q_OBJECT

public:
    explicit Packages(QObject *object = nullptr, bool autoLoad = true);

    void loadPackages(bool withChecksums = true, const std::atomic<bool> *cancel = nullptr);

    static QHash<QString, QHash<QString, ChecksumEntry> > loadAllChecksums(
        const QStringList &repoNames, const std::atomic<bool> *cancel = nullptr);

    void setChecksumCache(QHash<QString, QHash<QString, ChecksumEntry> > cache) {
        checksumCache = std::move(cache);
    }

    [[nodiscard]] ChecksumEntry getChecksumEntry(const QString &repo, const QString &package,
                                                 const QString &version, FileFormat format = FileFormat::Package) const;

    [[nodiscard]] const QMap<QString, RepoData> &getAvailablePackages() const { return availableCache; }

    [[nodiscard]] const QMap<QString, SlackBuildRepoData> &getAvailableSlackBuilds() const { return slackBuildCache; }

    [[nodiscard]] const QList<PkgInfo> &getOrphanPackages() const { return orphanCache; }

    [[nodiscard]] const QSet<QString> &getInstalledNames() const { return installedNamesCache; }

    [[nodiscard]] PkgInfo getPackageInfo(const QString &repo, const QString &package, const QString &version) const;

    [[nodiscard]] SlackBuildInfo getSlackBuildInfo(const QString &repo, const QString &name,
                                                   const QString &version) const;

    static QStringList listPackageFiles(const QString &name, const QString &version);

    static bool splitPackageParts(QStringView rawName, QString &outName, QString &outVersion);

private:
    static void parseRepoPackages(const QString &repoPath, const QString &repoName,
                                  const QHash<QString, QString> &localPkgVersions, QSet<QString> &packagesFoundInRepos,
                                  QList<PkgInfo> &packageList, bool &outHasCats, const std::atomic<bool> *cancel);

    static void parseRepoSlackBuilds(const QString &repoPath, const QString &repoName, const QString &expectedTag,
                                     const QHash<QString, QString> &localPkgVersions,
                                     const QSet<QString> &packagesFoundInRepos,
                                     QList<SlackBuildInfo> &sbList, bool &outHasCats, const std::atomic<bool> *cancel);

    static QHash<QString, ChecksumEntry> parseRepoChecksums(const QString &repoPath,
                                                            const std::atomic<bool> *cancel = nullptr);

    QHash<QString, QHash<QString, ChecksumEntry> > checksumCache{};
    QMap<QString, RepoData> availableCache{};
    QMap<QString, SlackBuildRepoData> slackBuildCache{};
    QList<PkgInfo> orphanCache{};
    QSet<QString> installedNamesCache{};
};

#endif
