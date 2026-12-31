/**
 * @file SlackBuildEnvDialog.cpp
 * @brief Implementation of SlackBuildEnvDialog with editable second column and temporary global override.
 */

#include <QHeaderView>

#include <SlackBuildEnvDialog.hpp>

/**
 * @brief Constructs the dialog with a temporary global field and a 2-column editable table.
 * @param globalEnv Current effective global SlackBuild environment variables.
 * @param items List of queued SlackBuilds and their current temporary environment variables.
 * @param parent Parent widget.
 */
SlackBuildEnvDialog::SlackBuildEnvDialog(const QString &globalEnv,
                                         const QList<SlackBuildEnvItem> &items,
                                         QWidget *parent)
    : Dialog(parent, Qt::ApplicationModal) {
    this->setAttribute(Qt::WA_DeleteOnClose, false);
    this->setWindowTitle(tr("SlackBuild Environment Variables"));
    this->setMinimumSize(720, 420);

    globalLabel = new QLabel(tr("Global Environment Variables (this queue only):"), this);

    globalEnvEdit = new QLineEdit(globalEnv, this);
    globalEnvEdit->setPlaceholderText(tr("e.g. MAKEFLAGS=-j8 PKGTYPE=tgz"));

    noteLabel = new QLabel(tr("Changes made here are temporary and do not overwrite global settings."), this);
    QFont noteFont = noteLabel->font();
    noteFont.setItalic(true);
    noteLabel->setFont(noteFont);
    QPalette notePal = noteLabel->palette();
    notePal.setColor(QPalette::WindowText, notePal.color(QPalette::Active, QPalette::PlaceholderText));
    noteLabel->setPalette(notePal);

    tableModel = new QStandardItemModel(static_cast<int>(items.size()), 2, this);
    tableModel->setHorizontalHeaderLabels({tr("SlackBuild"), tr("Environment Variables")});

    for (int row = 0; row < items.size(); ++row) {
        auto *nameItem = new QStandardItem(items.at(row).label); // NOLINT
        nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);

        auto *envItem = new QStandardItem(items.at(row).env); // NOLINT
        envItem->setFlags(envItem->flags() | Qt::ItemIsEditable);

        tableModel->setItem(row, 0, nameItem);
        tableModel->setItem(row, 1, envItem);
    }

    envTable = new TableView(this);
    envTable->setModel(tableModel);
    envTable->setEditTriggers(QAbstractItemView::DoubleClicked |
                              QAbstractItemView::SelectedClicked |
                              QAbstractItemView::EditKeyPressed |
                              QAbstractItemView::AnyKeyPressed);
    envTable->setSelectionMode(QAbstractItemView::SingleSelection);
    envTable->setSelectionBehavior(QAbstractItemView::SelectItems);
    envTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    envTable->horizontalHeader()->setStretchLastSection(true);

    btnCancel = new QPushButton(tr("Cancel"), this);
    btnApply = new QPushButton(tr("Apply Variables"), this);
    btnApply->setDefault(true);

    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnApply, &QPushButton::clicked, this, &SlackBuildEnvDialog::onApplyClicked);

    buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    buttonLayout->addWidget(btnCancel);
    buttonLayout->addWidget(btnApply);

    mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(globalLabel);
    mainLayout->addWidget(globalEnvEdit);
    mainLayout->addWidget(noteLabel);
    mainLayout->addSpacing(6);
    mainLayout->addWidget(envTable);
    mainLayout->addLayout(buttonLayout);
}

/**
 * @brief Destructor releasing the table model entries.
 */
SlackBuildEnvDialog::~SlackBuildEnvDialog() {
    if (tableModel)
        tableModel->clear();
}

/**
 * @brief Returns the trimmed temporary global environment string.
 */
QString SlackBuildEnvDialog::globalEnv() const {
    return globalEnvEdit->text().trimmed();
}

/**
 * @brief Returns the per-row environment strings aligned with the input items order.
 */
QStringList SlackBuildEnvDialog::packageEnvs() const {
    QStringList envs;
    const int rows = tableModel->rowCount();
    envs.reserve(rows);

    for (int row = 0; row < rows; ++row) {
        const QStandardItem *item = tableModel->item(row, 1);
        envs.append(item ? item->text().trimmed() : QString{});
    }

    return envs;
}

/**
 * @brief Forces focus off any active cell editor before accepting so inline edits are committed.
 */
void SlackBuildEnvDialog::onApplyClicked() {
    btnApply->setFocus();
    this->accept();
}