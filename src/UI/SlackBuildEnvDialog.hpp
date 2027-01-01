/**
 * @file SlackBuildEnvDialog.hpp
 * @brief Dialog for editing temporary global and per-SlackBuild environment variables for a transaction.
 */

#ifndef SLACKBUILDENVDIALOG_HPP
#define SLACKBUILDENVDIALOG_HPP

#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QPushButton>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <Dialog.hpp>
#include <TableView.hpp>

/**
 * @struct SlackBuildEnvItem
 * @brief Display label and temporary environment variables string for one queued SlackBuild.
 */
struct SlackBuildEnvItem {
    QString label{};
    QString env{};
};

/**
 * @class SlackBuildEnvDialog
 * @brief Modal dialog allowing temporary override of global and per-SlackBuild environment variables.
 */
class SlackBuildEnvDialog final : public Dialog {
    Q_OBJECT

public:
    explicit SlackBuildEnvDialog(const QString &globalEnv, const QList<SlackBuildEnvItem> &items,
                                 QWidget *parent = nullptr);

    ~SlackBuildEnvDialog() override;

    [[nodiscard]] QString globalEnv() const { return globalEnvEdit ? globalEnvEdit->text().trimmed() : QString{}; }

    [[nodiscard]] QStringList packageEnvs() const;

private:
    void populateRows(const QList<SlackBuildEnvItem> &items) const;

    void onApplyClicked();

    QHBoxLayout *buttonLayout{};
    QLabel *globalLabel{}, *noteLabel{};
    QLineEdit *globalEnvEdit{};
    QPushButton *btnApply{}, *btnCancel{};
    QStandardItemModel *tableModel{};
    QVBoxLayout *mainLayout{};

    TableView *envTable{};
};

#endif
