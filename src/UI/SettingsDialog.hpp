/**
 * @file SettingsDialog.hpp
 * @brief Header for managing application preferences, commands, and administrative settings.
 */

#ifndef SETTINGSDIALOG_HPP
#define SETTINGSDIALOG_HPP

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QTabWidget>
#include <QVBoxLayout>

#include <AdminConfigManager.hpp>
#include <Dialog.hpp>
#include <SettingsManager.hpp>

/**
 * @class SettingsDialog
 * @brief Dialog window for managing application-wide settings, external commands, and administrative actions.
 */
class SettingsDialog : public Dialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);

    ~SettingsDialog() override;

    void syncAdminConfig() const;

signals:
    void settingsChanged();

    void adminConfigSaveRequested(const QString &payload);

private:
    void syncAdminWidgets() const;

    void onAutostartToggled(bool checked) const;

    void onStartMaximizedToggled(bool checked) const;

    void onStartMinimizedToggled(bool checked) const;

    void onConfirmSelectUpdatesToggled(bool checked) const;

    void onOfficialUpdatesOnlyToggled(bool checked) const;

    void onAttachPatchesToggled(bool checked);

    void onAttachTestingToggled(bool checked);

    void onDownloadMethodChanged(int index);

    void onExtraParamsChanged(const QString &params);

    void onVerifySignatureToggled(bool checked);

    void onVerifyChecksumToggled(bool checked);

    void onPreferredChecksumChanged(const QString &checksum);

    void onKeepCacheToggled(bool checked);

    void onSlackBuildGlobalEnvChanged(const QString &env);

    void onPostInstallItemChanged(const QListWidgetItem *item);

    void addPostInstallTask(const QString &label, PostInstallTask task) const;

    void onCheckOnlyOfficialUpdatesToggled(bool checked) const;

    void onBakOrigOverwriteToggled(bool checked) const;

    void onIncludeSlackBuildsToggled(bool checked);

    QCheckBox *autostartCheckBox{}, *startMaximizedCB{}, *startMinimizedCB{};
    QCheckBox *confirmUpdateCB{}, *officialUpdatesOnlyCB{}, *ckOnlyOfficialUpdateCB{};
    QCheckBox *attachPatchesCB{}, *attachTestingCB{}, *includeSlackBuildsCB{}, *verifySignatureCB{};
    QCheckBox *bakOrigOverwriteCB{}, *keepCacheCB{}, *verifyChecksumCB{};
    QComboBox *downloadMethodCombo{}, *checksumComboBox{};
    QFrame *hLine{};
    QGroupBox *verificationGroup{}, *cacheGroup{}, *slackBuildEnvGroup{}, *postInstallGroup{}, *startupGroup{};
    QGroupBox *updateOptionGroup{}, *repoGroup{}, *downloadCommandsGroup{};
    QHBoxLayout *checksumSelectLayout{};
    QLabel *downloadMethodLabel{}, *extraParamsLabel{}, *preferredChecksumLabel{}, *slackBuildEnvLabel{};
    QLineEdit *extraParamsEdit{}, *slackBuildEnvEdit{};
    QListWidget *postInstallList{};
    QTabWidget *tabWidget{};
    QVBoxLayout *adminLayout{}, *verificationLayout{}, *cacheLayout{}, *slackBuildEnvLayout{};
    QVBoxLayout *postInstallLayout{}, *mainLayout{};
    QVBoxLayout *commandsLayout{}, *downloadCommandsLayout{}, *interfaceLayout{};
    QVBoxLayout *startupLayout{}, *updateOptionsLayout{}, *repoLayout{};
    QWidget *interfaceTab{}, *commandsTab{}, *adminTab{};

    SettingsManager *settingsManager{};
    AdminConfigManager *adminConfigManager{};
};

#endif
