/**
 * @file InstallPackage.hpp
 * @brief Header for inspecting and installing local Slackware package archives with dependency resolution.
 */

#ifndef INSTALLPACKAGE_HPP
#define INSTALLPACKAGE_HPP

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QThread>
#include <QVBoxLayout>

#include <Dialog.hpp>

namespace InstallPackage {

/**
 * @struct DependencyResolution
 * @brief State of a package dependency resolved against the system and repositories.
 */
struct DependencyResolution {
    QString name{};
    QString version{};
    QString repo{};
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
    bool isValid{false};
};

/**
 * @class PackageAnalyzerWorker
 * @brief Background worker to parse package archives and resolve repository dependencies without blocking UI.
 */
class PackageAnalyzerWorker final : public QObject {
    Q_OBJECT

public:
    explicit PackageAnalyzerWorker(QObject *parent = nullptr);

public slots:
    void analyze(const QString &packageFilePath);

signals:
    void analysisFinished(const PackageMetadata &metadata, bool isInstalled,
                          const QString &installedVersion,
                          const QList<DependencyResolution> &toInstallDeps,
                          const QStringList &unresolvableDeps);

private:
    static PackageMetadata extractArchiveMetadata(const QString &filePath);
    static QString resolveRepositoryForPackage(const QString &packageName, const QString &buildTag, QString &outCleanRepoName);
    static bool findPackageInRepo(const QString &repoName, const QString &pkgName, QString &outVer);
};

/**
 * @class Install
 * @brief Standalone dialog for viewing package details, resolving dependencies, and executing install actions.
 */
class Install final : public Dialog {
    Q_OBJECT

public:
    explicit Install(QWidget *parent = nullptr);
    ~Install() override;

    void setPackage(const QString &packageFilePath);

signals:
    void requestAnalysis(const QString &packageFilePath);

private slots:
    void onAnalysisFinished(const PackageMetadata &meta, bool installed,
                            const QString &installedVer,
                            const QList<DependencyResolution> &toInstallDeps,
                            const QStringList &unresolvableDeps);

private:
    void setupUi();

    QString currentPackagePath{};
    PackageMetadata metadata{};

    bool isInstalled{false};
    QString installedVersion{};
    QList<DependencyResolution> dependenciesToInstall{};
    QStringList unresolvableDependencies{};

    // Top Header: Name on the left, Status on the right
    QLabel *lblName{};
    QLabel *lblStatusRight{};
    QLabel *lblVersionAndRepo{};

    // Missing unresolvable dependencies container (red)
    QWidget *missingBox{};
    QLabel *lblMissingTitle{};
    QLabel *lblMissingList{};

    // Resolvable dependencies container (to be installed from repo)
    QWidget *toInstallBox{};
    QLabel *lblToInstallTitle{};
    QLabel *lblToInstallList{};

    // Description text edit
    QTextEdit *txtDescription{};

    // Bottom action buttons
    QPushButton *btnAction{};
    QPushButton *btnRemove{};
    QPushButton *btnCancel{};

    QThread workerThread;
    PackageAnalyzerWorker *worker{};
};

} // namespace InstallPackage

#endif // INSTALLPACKAGE_HPP