/**
 * @file SummaryDialog.hpp
 * @brief Header for summary of packages actions using TreeWidget (QTreeView based).
 */

#ifndef SUMMARYDIALOG_HPP
#define SUMMARYDIALOG_HPP

#include <QLabel>
#include <QPushButton>

#include <Dialog.hpp>
#include <RepositoryTab.hpp>
#include <TreeWidget.hpp>

/**
 * @class SummaryDialog
 * @brief Dialog window that displays a structured staging summary of packages and SlackBuild actions.
 */
class SummaryDialog : public Dialog {
    Q_OBJECT

public:
    explicit SummaryDialog(QWidget *parent = {});

    ~SummaryDialog() override;

    void loadTransaction(const QList<PendingPkg> &installs, const QList<PendingPkg> &updates,
                         const QList<PendingPkg> &reinstalls, const QList<PendingPkg> &rollbacks,
                         const QList<PendingPkg> &removes, const QList<PendingPkg> &builds = {},
                         const QList<PendingPkg> &updateBuilds = {}, const QList<PendingPkg> &rebuilds = {},
                         const QString &initialGlobalSbEnv = {});

    [[nodiscard]] const QList<PendingPkg> &builds() const { return m_builds; }

    [[nodiscard]] const QList<PendingPkg> &updateBuilds() const { return m_updateBuilds; }

    [[nodiscard]] const QList<PendingPkg> &rebuilds() const { return m_rebuilds; }

    [[nodiscard]] QString globalSlackBuildEnv() const { return m_tempGlobalSbEnv; }

    [[nodiscard]] bool hasGlobalSlackBuildEnvOverride() const { return m_globalSbEnvModified; }

    int exec() override;

private:
    static QString formatPackageLabel(const PendingPkg &pkg);

    static QList<QPair<QString, QList<PendingPkg> > > groupByRepo(const QList<PendingPkg> &pkgs);

    void rebuildTree();

    void onBuildOptionsClicked();

    [[nodiscard]] int addInstallGroup(const QString &title, const QList<PendingPkg> &pkgs) const;

    [[nodiscard]] int addGroup(const QString &title, const QList<PendingPkg> &pkgs) const;

    void onConfirmClicked() { this->accept(); }

    void onCancelClicked() { this->reject(); }

    QHBoxLayout *bottomLayout{}, *buttonLayout{};
    QLabel *totalStatsLabel{}, *headerLabel{};
    QPushButton *btnBuildOptions{}, *confirmBtn{}, *cancelBtn{};
    QVBoxLayout *mainLayout{};

    TreeWidget *summaryTree{};
    QStandardItemModel *summaryModel{};

    QList<PendingPkg> m_installs{}, m_updates{}, m_reinstalls{}, m_rollbacks{}, m_removes{};
    QList<PendingPkg> m_builds{}, m_updateBuilds{}, m_rebuilds{};
    QString m_tempGlobalSbEnv{};
    bool m_globalSbEnvModified{false};
    int totalCount{0};
};

#endif
