/**
 * @file CustomRepoDialog.cpp
 * @brief Implementation for adding custom mirror/repository URLs manually.
 */

#include <QMessageBox>

#include <CustomRepoDialog.hpp>

/**
 * @brief Constructs a CustomRepoDialog based on the target mode.
 * @param mode Mode::OfficialMirror, Mode::ThirdPartyRepo, Mode::OfficialSlackBuild, or Mode::ThirdPartySlackBuild.
 * @param parent Parent widget.
 */
CustomRepoDialog::CustomRepoDialog(const Mode mode, QWidget *parent) : Dialog(parent), mode(mode) {
    this->setAttribute(Qt::WA_DeleteOnClose, false);
    this->setMinimumWidth(450);
    this->fixed();

    urlEdit = new QLineEdit(this);
    urlEdit->setPlaceholderText(tr("https://... or http://..."));

    formLayout = new QFormLayout();
    if (mode == Mode::OfficialMirror) {
        this->setWindowTitle(tr("Add Custom Official Mirror"));
        formLayout->addRow(tr("Mirror URL") + ":", urlEdit);
    } else if (mode == Mode::OfficialSlackBuild) {
        this->setWindowTitle(tr("Official SlackBuild Repository"));
        formLayout->addRow(tr("SlackBuild URL") + ":", urlEdit);
    } else if (mode == Mode::ThirdPartySlackBuild) {
        this->setWindowTitle(tr("Add SlackBuild Repository"));
        nameEdit = new QLineEdit(this);
        nameEdit->setPlaceholderText(tr("Repository Name"));
        tagEdit = new QLineEdit(this);
        tagEdit->setPlaceholderText(tr("Optional build tag (e.g., _custom)"));
        formLayout->addRow(tr("Repo Name") + ":", nameEdit);
        formLayout->addRow(tr("Repo URL") + ":", urlEdit);
        formLayout->addRow(tr("Build Tag") + ":", tagEdit);
    } else {
        this->setWindowTitle(tr("Add Custom Repository"));
        nameEdit = new QLineEdit(this);
        nameEdit->setPlaceholderText(tr("Repository Name"));
        formLayout->addRow(tr("Repo Name") + ":", nameEdit);
        formLayout->addRow(tr("Repo URL") + ":", urlEdit);
    }

    buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &CustomRepoDialog::onAccept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    mainLayout = new QVBoxLayout(this);
    mainLayout->addLayout(formLayout);
    mainLayout->addSpacing(10);
    mainLayout->addWidget(buttonBox);
}

/**
 * @brief Validates inputs before accepting the dialog.
 */
void CustomRepoDialog::onAccept() {
    const bool needsName = (mode == Mode::ThirdPartyRepo || mode == Mode::ThirdPartySlackBuild);
    if (needsName && name().isEmpty()) {
        QMessageBox::warning(this, tr("Input Error"), tr("Repository name cannot be empty."));
        nameEdit->setFocus();
        return;
    }

    if (url().isEmpty()) {
        QMessageBox::warning(this, tr("Input Error"), tr("URL cannot be empty."));
        urlEdit->setFocus();
        return;
    }

    if (name().contains(u'=') || name().contains(u';') || url().contains(u'|') || url().contains(u';') ||
        tag().contains(u'|') || tag().contains(u';')) {
        QMessageBox::warning(this, tr("Input Error"), tr("Fields cannot contain '=', ';', or '|'."));
        return;
    }

    this->accept();
}
