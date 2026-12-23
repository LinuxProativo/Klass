/**
 * @file MirrorManager.hpp
 * @brief Header for configure mirrors and SlackBuilds using MirrorManager class.
 */

#ifndef MIRRORMANAGER_HPP
#define MIRRORMANAGER_HPP

#include <QCheckBox>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QVBoxLayout>

#include <Dialog.hpp>
#include <Mirrors.hpp>
#include <RepoVerificationManager.hpp>
#include <TableView.hpp>

/**
 * @class MirrorManager
 * @brief Provides a tabbed dialog for managing binary repositories and SlackBuild repositories.
 */
class MirrorManager final : public Dialog {
    Q_OBJECT

public:
    explicit MirrorManager(QWidget *parent = nullptr);

    ~MirrorManager() override;

    [[nodiscard]] QLineEdit *officialMirrorWidget() const { return officialMirror; }

    [[nodiscard]] bool pendingUpdate() const { return pending_update; }

    void pendingUpdate(const bool pending) { pending_update = pending; }

    void thirdMirrorUpdate(const QList<Mirrors::MirrorPlusEntry> &entries);

    void thirdMirrorUpdate(const QStringList &names);

    void populate() const;

signals:
    void mirrorChangeRequested(const QString &url);

    void reposEnable(const QList<Mirrors::MirrorPlusEntry> &entries);

    void reposRemoved(const QStringList &names);

    void slackBuildMirrorChangeRequested(const QString &url);

    void slackBuildReposEnable(const QList<Mirrors::SlackBuildRepoEntry> &entries);

    void slackBuildReposRemoved(const QStringList &names);

    void officialBranchesChanged(const Mirrors::OfficialBranches &branches);

    void repoVerificationChanged(const RepoVerificationEntry &entry);

    void dialogClosed();

protected:
    void showEvent(QShowEvent *event) override;

    void hideEvent(QHideEvent *event) override;

private:
    void onChangeClicked();

    void onAddCustomOfficialClicked();

    void onAddClicked();

    void onAddCustomThirdClicked();

    void onRemoveClicked();

    void onVerificationClicked();

    void onChangeSlackBuildClicked();

    void onAddSlackBuildClicked();

    void onRemoveSlackBuildClicked();

    void updateSelectionButtons() const;

    QTabWidget *tabWidget{};
    QWidget *repositoriesTab{}, *slackBuildsTab{};
    QHBoxLayout *officialLayout{}, *officialBranchesLayout{}, *repositoryLayout{};
    QHBoxLayout *sbOfficialLayout{}, *sbRepositoryLayout{};
    QLineEdit *officialMirror{}, *officialSlackBuild{};
    QCheckBox *checkPasture{}, *checkTesting{}, *checkExtra{};
    QPushButton *btnChange{}, *btnAddCustomOfficial{};
    QPushButton *btnChangeSlackBuild{}, *btnAddSlackBuild{}, *btnRemoveSlackBuild{};
    QPushButton *btnAdd{}, *btnAddCustomThird{}, *btnRemove{}, *btnVerification{};
    QStandardItemModel *model{}, *sbModel{};
    QVBoxLayout *buttonLayout{}, *repoTabLayout{}, *mainLayout{};
    QVBoxLayout *sbButtonLayout{}, *sbTabLayout{};

    TableView *repositoryList{}, *slackBuildList{};
    bool pending_update{false};
};

#endif
