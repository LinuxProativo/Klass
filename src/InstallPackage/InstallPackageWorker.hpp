/**
 * @file InstallPackageWorker.hpp
 * @brief Header for background Slackware package archive inspection and dependency resolution.
 */

#ifndef INSTALLPACKAGEWORKER_HPP
#define INSTALLPACKAGEWORKER_HPP

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

/**
 * @struct DependencyResolution
 * @brief State and download metadata of a package dependency resolved against the system and repositories.
 */
struct DependencyResolution {
    QString name{};
    QString version{};
    QString repo{};
    QString category{};
    QString downloadUrl{};
    QString ascUrl{};
    QString md5{};
    QString ascMd5{};
    bool isInstalled{false};
    bool isAvailableInRepo{false};
};

/**
 * @struct PackageMetadata
 * @brief Extracted metadata from a Slackware package archive.
 */
struct PackageMetadata {
    QString name{};
    QString version{};
    QString cleanDescription{};
    QStringList rawDependencies{};
    QString buildTag{};
    QString mappedRepository{};
    bool hasSlackRequired{false};
    bool isValid{false};
};

/**
 * @class InstallPackageWorker
 * @brief Background worker to parse package archives and resolve repository dependencies without blocking UI.
 */
class InstallPackageWorker final : public QObject {
    Q_OBJECT

public:
    explicit InstallPackageWorker(QObject *parent = nullptr) : QObject(parent) {}

public slots:
    void analyze(const QString &packageFilePath);

signals:
    void analysisFinished(const PackageMetadata &metadata, bool isInstalled,
                          const QString &installedVersion,
                          const QList<DependencyResolution> &toInstallDeps,
                          const QStringList &unresolvableDeps);

private:
    static QString readRepoPackagesText(const QString &repoName);

    static void resolveDependenciesDownloadInfo(QList<DependencyResolution> &deps);

    static PackageMetadata extractArchiveMetadata(const QString &filePath);

    static QString resolveRepositoryForPackage(const QString &packageName, const QString &buildTag,
                                               QString &outCleanRepoName);

    static bool findPackageInRepo(const QString &repoName, const QString &pkgName, QString &outVer);

    static QStringList findPackageDepsInRepo(const QString &repoName, const QString &pkgName,
                                             const QString &pkgVersion, bool *outFoundPkg = nullptr);
};

#endif
