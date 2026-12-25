/**
 * @file PackageDetailsController.cpp
 * @brief Implementation of PackageDetailsController for Info and Files panel updates.
 */

#include <Debug.hpp>
#include <PackageDetailsController.hpp>
#include <SlackwareUtils.hpp>

/**
 * @brief Constructs the controller and wires lazy file-list loading on tab switch.
 * @param packagesManager Shared package/SlackBuild repository manager.
 * @param detailsTab Tab widget holding the Info and Files tabs.
 * @param infoText Read-only text view displaying metadata fields and description.
 * @param fileModel String list model backing the Files tree widget.
 * @param parent Optional QObject parent.
 */
PackageDetailsController::PackageDetailsController(Packages *packagesManager, QTabWidget *detailsTab,
                                                   TextEdit *infoText, QStringListModel *fileModel, QObject *parent)
    : QObject(parent), packagesManager(packagesManager), detailsTab(detailsTab),
      infoText(infoText), fileModel(fileModel) {
    fieldFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    depMidFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    depLastFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    descFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    boldFormat.setFontWeight(QFont::Bold);
    normalFormat.setFontWeight(QFont::Normal);

    connect(detailsTab, &QTabWidget::currentChanged, this, [this](const int index) {
        if (index == 1)
            updateFileList();
    });
}

/**
 * @brief Populates Info and Files panels for the currently selected table row.
 * @param rowData Row snapshot from PackageTableModel.
 * @param fallbackRepoName Tab-level repository name used if row repoName is empty.
 * @param mirrorMap Active mirror URL map keyed by repository name.
 * @param isSlackBuild True for SlackBuild tabs, false for binary package tabs.
 */
void PackageDetailsController::showDetails(const PackageRowData &rowData, const QString &fallbackRepoName,
                                           const QMap<QString, QString> &mirrorMap, const bool isSlackBuild) {
    QString repoName = rowData.repoName;
    if (repoName.isEmpty())
        repoName = fallbackRepoName;
    Debug::msg("Active repository context", "PackageDetailsController", {DColor::Violet, repoName});

    if (repoName == SLACK_OTHERS)
        repoName.clear();

    if (isSlackBuild)
        renderSlackBuildInfo(rowData, repoName, mirrorMap);
    else
        renderBinaryInfo(rowData, repoName, mirrorMap);

    if (activeFileSignature != (selectedPkgName + u'-' + selectedPkgVersion))
        activeFileSignature.clear();

    if (detailsTab->currentIndex() == 1) {
        updateFileList();
    } else {
        fileModel->setStringList({});
        detailsTab->setTabText(1, tr("Files"));
    }
}

/**
 * @brief Lazily loads installed files into the Files list model when the Files tab is active.
 */
void PackageDetailsController::updateFileList() {
    if (!selectedPkgInstalled || selectedPkgName.isEmpty()) {
        fileModel->setStringList({});
        detailsTab->setTabText(1, tr("Files"));
        activeFileSignature.clear();
        return;
    }

    const QString signature = selectedPkgName + u'-' + selectedPkgVersion;
    if (activeFileSignature == signature)
        return;

    activeFileSignature = signature;
    const QStringList files = Packages::listPackageFiles(selectedPkgName, selectedPkgVersion);
    fileModel->setStringList(files);
    detailsTab->setTabText(1, tr("Files") + QStringLiteral(" (%1)").arg(files.size()));
}

/**
 * @brief Renders detailed metadata for a binary package entry into infoText.
 * @param rowData Row data for the selected package.
 * @param repoName Resolved repository name (empty for orphan packages).
 * @param mirrorMap Active mirror URL map.
 */
void PackageDetailsController::renderBinaryInfo(const PackageRowData &rowData, const QString &repoName,
                                                const QMap<QString, QString> &mirrorMap) {
    const QString &name = rowData.name;
    const QString &version = rowData.version;
    const bool isInstalled = rowData.isInstalled;

    auto info = packagesManager->getPackageInfo(repoName, name, version);
    Debug::msg("Selected package target", "PackageDetailsController",
               {DColor::Cyan, QString("%1-%2").arg(name, version)});

    if (info.name.isEmpty() && isInstalled && !repoName.isEmpty())
        info = packagesManager->getPackageInfo({}, name, version);

    const QString mirrorUrl = mirrorMap.value(repoName, QString{});
    const ChecksumEntry pkgEntry = packagesManager->getChecksumEntry(repoName, name, version, FileFormat::Package);
    const ChecksumEntry ascEntry = packagesManager->getChecksumEntry(repoName, name, version, FileFormat::Asc);

    const QStringList labels = {
        tr("Package Name") + ":",
        tr("Package Version") + ":",
        tr("Package Repository") + ":",
        tr("Mirror URL") + ":",
        tr("Package Size") + ":",
        tr("Installed Package Size") + ":",
        tr("Package MD5") + ":",
        tr("Signature MD5") + ":",
        tr("Repository Path") + ":",
        tr("Package Required") + ":",
        tr("Package Conflicts") + ":",
        tr("Package Suggests") + ":"
    };

    setupTextFormats(labels);

    QTextCursor cursor(infoText->textCursor());
    cursor.setBlockFormat(fieldFormat);

    appendField(cursor, labels.at(0), name);
    appendField(cursor, labels.at(1), version);
    appendField(cursor, labels.at(2), repoName);
    appendField(cursor, labels.at(3), mirrorUrl);
    appendField(cursor, labels.at(4), info.compressedSize);
    appendField(cursor, labels.at(5), info.uncompressedSize);
    appendField(cursor, labels.at(6), pkgEntry.md5);
    appendField(cursor, labels.at(7), ascEntry.md5);
    appendField(cursor, labels.at(8), pkgEntry.relativePath);
    appendDependencyField(cursor, labels.at(9), info.required);
    appendDependencyField(cursor, labels.at(10), info.conflicts);
    appendDependencyField(cursor, labels.at(11), info.suggests);

    if (!info.detailedDesc.trimmed().isEmpty()) {
        if (!infoText->document()->isEmpty()) {
            cursor.insertBlock();
            cursor.setBlockFormat(fieldFormat);
        }

        cursor.setCharFormat(boldFormat);
        cursor.insertText(tr("Package Description") + ":");
        cursor.setBlockFormat(descFormat);
        cursor.insertText(QString(QChar::LineSeparator));
        cursor.setCharFormat(normalFormat);

        QString flatDesc = info.detailedDesc;
        flatDesc.replace(QStringLiteral("\r\n"), QString(QChar::LineSeparator));
        flatDesc.replace(QStringLiteral("\n"), QString(QChar::LineSeparator));
        cursor.insertText(flatDesc);
    }

    selectedPkgName = name;
    selectedPkgVersion = version;
    selectedPkgInstalled = isInstalled;
}

/**
 * @brief Renders detailed metadata for a SlackBuild entry into infoText.
 * @param rowData Row data for the selected SlackBuild.
 * @param repoName Resolved SlackBuild repository name.
 * @param mirrorMap Active SlackBuild mirror URL map.
 */
void PackageDetailsController::renderSlackBuildInfo(const PackageRowData &rowData, const QString &repoName,
                                                    const QMap<QString, QString> &mirrorMap) {
    const QString &name = rowData.name;
    const QString &version = rowData.version;
    const SlackBuildInfo sb = packagesManager->getSlackBuildInfo(repoName, name, version);
    QString mirrorUrl = packagesManager->getAvailableSlackBuilds().value(repoName).mirrorUrl;
    if (mirrorUrl.isEmpty())
        mirrorUrl = mirrorMap.value(repoName, QString{});

    const QStringList labels = {
        tr("SlackBuild Name") + ":",
        tr("SlackBuild Version") + ":",
        tr("Installed Version") + ":",
        tr("SlackBuild Repository") + ":",
        tr("Mirror URL") + ":",
        tr("SlackBuild Location") + ":",
        tr("SlackBuild Files") + ":",
        tr("Download") + ":",
        tr("Download (x86_64)") + ":",
        tr("MD5SUM") + ":",
        tr("MD5SUM (x86_64)") + ":",
        tr("Required") + ":"
    };

    setupTextFormats(labels);

    QTextCursor cursor(infoText->textCursor());
    cursor.setBlockFormat(fieldFormat);

    appendField(cursor, labels.at(0), name);
    appendField(cursor, labels.at(1), sb.version);
    appendField(cursor, labels.at(2), sb.isInstalled ? sb.installedVersion : QString{});
    appendField(cursor, labels.at(3), repoName);
    appendField(cursor, labels.at(4), mirrorUrl);
    appendField(cursor, labels.at(5), sb.location);
    appendField(cursor, labels.at(6), sb.files);
    appendDependencyField(cursor, labels.at(7), sb.download.split(u' ', Qt::SkipEmptyParts).join(u','));
    appendDependencyField(cursor, labels.at(8), sb.downloadX86_64.split(u' ', Qt::SkipEmptyParts).join(u','));
    appendDependencyField(cursor, labels.at(9), sb.md5sum.split(u' ', Qt::SkipEmptyParts).join(u','));
    appendDependencyField(cursor, labels.at(10), sb.md5sumX86_64.split(u' ', Qt::SkipEmptyParts).join(u','));
    appendDependencyField(cursor, labels.at(11), sb.required.split(u' ', Qt::SkipEmptyParts).join(u','));

    if (!sb.shortDesc.trimmed().isEmpty()) {
        if (!infoText->document()->isEmpty()) {
            cursor.insertBlock();
            cursor.setBlockFormat(fieldFormat);
        }

        cursor.setCharFormat(boldFormat);
        cursor.insertText(tr("Short Description") + ":");
        cursor.setBlockFormat(descFormat);
        cursor.insertText(QString(QChar::LineSeparator));
        cursor.setCharFormat(normalFormat);
        cursor.insertText(sb.shortDesc.trimmed());
    }

    selectedPkgName = name;
    selectedPkgVersion = !sb.installedVersion.isEmpty() ? sb.installedVersion : version;
    selectedPkgInstalled = rowData.isInstalled;
}

/**
 * @brief Clears infoText and aligns tab stops and margins based on the widest field label.
 * @param labels Field labels that will be rendered in the Info panel.
 */
void PackageDetailsController::setupTextFormats(const QStringList &labels) {
    infoText->clear();
    const QFontMetrics metrics(infoText->font());
    int maxLabelWidth = 0;

    for (const QString &label: labels) {
        if (const int width = metrics.horizontalAdvance(label); width > maxLabelWidth)
            maxLabelWidth = width;
    }

    const int tabPosition = maxLabelWidth + 20;
    QList<QTextOption::Tab> tabs;
    tabs.append(QTextOption::Tab(tabPosition, QTextOption::LeftTab));

    fieldFormat.setTabPositions(tabs);
    depMidFormat.setLeftMargin(tabPosition);
    depLastFormat.setLeftMargin(tabPosition);
}

/**
 * @brief Appends a single "label \t value" field as a new block in the info panel.
 * @param cursor Cursor positioned at the end of infoText's document; advanced past the inserted block.
 * @param label Bold field name shown before the tab stop.
 * @param value Plain-text value shown after the tab stop; the field is skipped when blank.
 */
void PackageDetailsController::appendField(QTextCursor cursor, const QString &label, const QString &value) const {
    if (value.trimmed().isEmpty()) return;

    if (!infoText->document()->isEmpty()) {
        cursor.insertBlock();
        cursor.setBlockFormat(fieldFormat);
    }

    cursor.setCharFormat(boldFormat);
    cursor.insertText(label);
    cursor.setCharFormat(normalFormat);
    cursor.insertText(QStringLiteral("\t") + value);
}

/**
 * @brief Appends a label followed by a comma-separated dependency or URL list.
 * @param cursor Cursor positioned at the end of infoText's document; advanced past the inserted blocks.
 * @param label Bold field name shown before the first entry.
 * @param value Comma-separated list of values; the field is skipped when blank.
 */
void PackageDetailsController::appendDependencyField(QTextCursor cursor, const QString &label,
                                                     const QString &value) const {
    if (value.trimmed().isEmpty()) return;
    if (!infoText->document()->isEmpty())
        cursor.insertBlock();

    cursor.setBlockFormat(fieldFormat);
    cursor.setCharFormat(boldFormat);
    cursor.insertText(label);

    const QStringList depList = value.split(u',', Qt::SkipEmptyParts);
    cursor.setCharFormat(normalFormat);
    cursor.insertText(QStringLiteral("\t") + depList.at(0).trimmed());

    if (depList.size() == 1) {
        cursor.setBlockFormat(fieldFormat);
    } else {
        QTextBlockFormat firstDepFormat = fieldFormat;
        firstDepFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
        cursor.setBlockFormat(firstDepFormat);
    }

    for (int i = 1; i < depList.size(); ++i) {
        cursor.insertBlock();

        if (i == depList.size() - 1)
            cursor.setBlockFormat(depLastFormat);
        else
            cursor.setBlockFormat(depMidFormat);

        cursor.setCharFormat(normalFormat);
        cursor.insertText(depList.at(i).trimmed());
    }
}
