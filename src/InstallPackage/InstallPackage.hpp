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
#include <HelperController.hpp>
#include <InstallPackageWorker.hpp>
#include <Terminal.hpp>

/**
 * @class InstallPackage
 * @brief Standalone dialog for viewing package details, resolving dependencies, and executing install actions.
 */
class InstallPackage final : public Dialog {
    Q_OBJECT

public:
    explicit InstallPackage(QWidget *parent = nullptr);

    ~InstallPackage() override;

    void setPackage(const QString &packageFilePath);

signals:
    void requestAnalysis(const QString &packageFilePath);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void onAnalysisFinished(const PackageMetadata &meta, bool installed,
                            const QString &installedVer,
                            const QList<DependencyResolution> &toInstallDeps,
                            const QStringList &unresolvableDeps);

    void ensureHelper();

    void onActionClicked();

    void onRemoveClicked();

    QHBoxLayout *headerTopLayout{}, *buttonLayout{};
    QLabel *lblName{}, *lblStatusRight{}, *lblVersionAndRepo{};
    QLabel *lblMissingTitle{}, *lblMissingList{}, *lblToInstallTitle{}, *lblToInstallList{};
    QPushButton *btnAction{}, *btnRemove{};
    QTextEdit *txtDescription{};
    QVBoxLayout *mainLayout{}, *toInstallLayout{}, *missingLayout{};
    QWidget *missingBox{}, *toInstallBox{};

    HelperController *helper{};
    InstallPackageWorker *worker{};
    Terminal *terminalDialog{};

    QThread workerThread{};
    PackageMetadata metadata{};

    bool isInstalled{false};
    QList<DependencyResolution> dependenciesToInstall{};
    QString currentPackagePath{}, pendingPayload{}, pendingTerminalTitle{}, installedVersion{};
    QStringList unresolvableDependencies{};
};

#endif
