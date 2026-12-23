/**
 * @file CustomRepoDialog.hpp
 * @brief Header for adding custom mirror/repository URLs manually.
 */

#ifndef CUSTOMREPODIALOG_HPP
#define CUSTOMREPODIALOG_HPP

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QVBoxLayout>

#include <Dialog.hpp>

/**
 * @enum Mode
 * @brief Specifies the operational mode for repository input.
 */
enum class Mode {
    OfficialMirror,
    ThirdPartyRepo,
    OfficialSlackBuild,
    ThirdPartySlackBuild
};

/**
 * @class CustomRepoDialog
 * @brief Dialog for manually entering mirror, SlackBuild, or third-party repository details.
 */
class CustomRepoDialog final : public Dialog {
    Q_OBJECT

public:
    explicit CustomRepoDialog(Mode mode, QWidget *parent = {});

    ~CustomRepoDialog() override = default;

    void setUrl(const QString &initialUrl) const { urlEdit->setText(initialUrl); }

    [[nodiscard]] QString name() const { return nameEdit ? nameEdit->text().trimmed() : QString{}; }

    [[nodiscard]] QString url() const { return urlEdit->text().trimmed(); }

    [[nodiscard]] QString tag() const { return tagEdit ? tagEdit->text().trimmed() : QString{}; }

private:
    void onAccept();

    QDialogButtonBox *buttonBox{};
    QFormLayout *formLayout{};
    QLineEdit *nameEdit{}, *urlEdit{}, *tagEdit{};
    QVBoxLayout *mainLayout{};

    Mode mode;
};

#endif
