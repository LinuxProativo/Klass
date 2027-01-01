/**
 * @file HelperController.hpp
 * @brief Header for privileged helper process control.
 */

#ifndef HELPERCONTROLLER_HPP
#define HELPERCONTROLLER_HPP

#include <QLocalSocket>
#include <QObject>

#include <Process.hpp>
#include <Terminal.hpp>

enum class PendingAction {
    None,
    Update,
    UpdateResume,
    SetMirror,
    SetOfficialBranches,
    SetRepoVerification,
    EnableRepo,
    DisableRepo,
    SetSlackBuildMirror,
    EnableSlackBuildRepo,
    DisableSlackBuildRepo,
    AddRule,
    ApplyRules,
    DeleteRule,
    EditRule,
    ProcessTransaction,
    SaveAdminConfig,
    ResolveNewConfig
};

/**
 * @class HelperController
 * @brief Controls the privileged helper process and all communication with it.
 */
class HelperController final : public QObject {
    Q_OBJECT

public:
    explicit HelperController(Terminal *dialog, QObject *parent = nullptr);

    ~HelperController() override;

    void setupHelper(PendingAction pending);

    [[nodiscard]] QLocalSocket *socket() const { return helperSocket; }

    [[nodiscard]] PendingAction pendingAct() const { return pendingAction; }

    void setPendingAct(const PendingAction act) { pendingAction = act; }

signals:
    void helperReady();

    void helperFailed();

    void updateFinished();

    void updateFailed(const QString &reason);

    void updateCancelled();

    void updateRules();

    void mirrorUpdated();

    void reposEnabled();

    void reposDisabled();

    void slackBuildMirrorUpdated();

    void slackBuildReposEnabled();

    void slackBuildReposDisabled();

    void officialBranchesUpdated();

    void repoVerificationSaved();

    void adminConfigSaved();

    void transactionFinished();

    void transactionFailed(const QString &reason);

    void transactionCancelled();

    void verificationAlert(const QString &alertType, const QString &repo, const QString &detail);

    void newConfigFinished();

    void rootConfigDataReceived(const QString &oldText, const QString &newText, const QString &oldPath,
                                const QString &newPath);

private:
    void onHelperConnected();

    void onHelperSocketError(QLocalSocket::LocalSocketError error);

    void onFinished(int exitCode, QProcess::ExitStatus);

    void onHelperReadyRead();

    QLocalSocket *helperSocket{};
    Process *proc{};
    QPointer<Terminal> terminalDialog{};
    QByteArray readBuffer{};

    PendingAction pendingAction{PendingAction::None};
    QString socketName{};
    int countConnect{0};
    bool helperShutdownRequested{false};
};

#endif
