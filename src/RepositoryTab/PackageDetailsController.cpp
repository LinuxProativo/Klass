/**
 * @file PackageDetailsController.cpp
 * @brief Implementation of PackageDetailsController for Info, Files, and lazy async README panel updates.
 */

#include <QDir>
#include <QFile>
#include <QSignalBlocker>
#include <QtConcurrent>

#include <Debug.hpp>
#include <PackageDetailsController.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

/**
 * @brief Constructs the controller and wires lazy Files and README loading on tab switch.
 * @param packagesManager Shared package/SlackBuild repository manager.
 * @param detailsTab Tab widget holding Info, Files, and README tabs.
 * @param infoText Read-only text view displaying metadata fields and description.
 * @param fileModel String list model backing the Files tree widget.
 * @param readmeCombo Selector displayed when a SlackBuild provides multiple README files.
 * @param readmeText Read-only text view displaying the selected README content.
 * @param parent Optional QObject parent.
 */
PackageDetailsController::PackageDetailsController(Packages *packagesManager, QTabWidget *detailsTab,
                                                   TextEdit *infoText, QStringListModel *fileModel,
                                                   QComboBox *readmeCombo, TextEdit *readmeText, QObject *parent)
    : QObject(parent), packagesManager(packagesManager), detailsTab(detailsTab),
      infoText(infoText), fileModel(fileModel), readmeCombo(readmeCombo), readmeText(readmeText) {
    fieldFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    depMidFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    depLastFormat.setLineHeight(150, QTextBlockFormat::ProportionalHeight);
    descFormat.setLineHeight(100, QTextBlockFormat::ProportionalHeight);
    boldFormat.setFontWeight(QFont::Bold);
    normalFormat.setFontWeight(QFont::Normal);

    readmeWatcher = new QFutureWatcher<ReadmeFetchResult>(this);
    connect(readmeWatcher, &QFutureWatcher<ReadmeFetchResult>::finished, this,
            &PackageDetailsController::onReadmeLoaded);
    connect(readmeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &PackageDetailsController::onReadmeSelectionChanged);

    connect(detailsTab, &QTabWidget::currentChanged, this, [this](const int index) {
        if (index == FILES_TAB_INDEX)
            updateFileList();
        else if (index == README_TAB_INDEX)
            updateReadme();
    });
}

/**
 * @brief Destructor cancelling and waiting for any in-flight README download safely.
 */
PackageDetailsController::~PackageDetailsController() {
    latestReadmeReqId->fetch_add(1, std::memory_order_relaxed);
    if (readmeWatcher && readmeWatcher->isRunning())
        readmeWatcher->waitForFinished();
}

/**
 * @brief Extracts all safe README* filenames from SLACKBUILD FILES, placing plain "README" first.
 * @param filesField Raw space-separated SLACKBUILD FILES value.
 * @return Ordered list of README filenames.
 */
QStringList PackageDetailsController::extractReadmeFiles(const QString &filesField) {
    QStringList readmes;
    for (const QString &token: filesField.split(u' ', Qt::SkipEmptyParts)) {
        const QString name = token.trimmed();
        if (!name.startsWith(QLatin1String("README"), Qt::CaseInsensitive))
            continue;
        if (name.contains(u'/') || name.contains(u'\\') || name.contains(QLatin1String("..")))
            continue;
        if (!readmes.contains(name))
            readmes.append(name);
    }

    for (int i = 1; i < readmes.size(); ++i) {
        if (readmes.at(i).compare(QLatin1String("README"), Qt::CaseInsensitive) == 0) {
            readmes.move(i, 0);
            break;
        }
    }

    return readmes;
}

/**
 * @brief Builds the remote SlackBuild directory URL with trailing slash.
 * @param mirrorUrl Repository base mirror URL.
 * @param location Raw SLACKBUILD LOCATION value.
 * @return Normalized remote directory URL.
 */
QString PackageDetailsController::buildSlackBuildFolderUrl(QString mirrorUrl, QString location) {
    if (!mirrorUrl.isEmpty() && !mirrorUrl.endsWith(u'/'))
        mirrorUrl += u'/';

    if (location.startsWith(QLatin1String("./")))
        location = location.mid(2);
    while (location.startsWith(u'/'))
        location = location.mid(1);
    if (!location.isEmpty() && !location.endsWith(u'/'))
        location += u'/';

    return mirrorUrl + location;
}

/**
 * @brief Reads a UTF-8 text file if it exists and is readable.
 * @param path Absolute file path.
 * @param outText Output string receiving file content.
 * @return True if read succeeded, false otherwise.
 */
bool PackageDetailsController::readTextFile(const QString &path, QString &outText) {
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    outText = QString::fromUtf8(file.readAll());
    return true;
}

/**
 * @brief Populates Info, Files, and README panels for the currently selected table row.
 * @param rowData Row snapshot from PackageTableModel.
 * @param fallbackRepoName Tab-level repository name used if row repoName is empty.
 * @param mirrorMap Active mirror URL map keyed by repository name.
 * @param isSlackBuild True for SlackBuild tabs/rows, false for binary package tabs/rows.
 */
void PackageDetailsController::showDetails(const PackageRowData &rowData, const QString &fallbackRepoName,
                                           const QMap<QString, QString> &mirrorMap, const bool isSlackBuild) {
    QString repoName = rowData.repoName;
    if (repoName.isEmpty())
        repoName = fallbackRepoName;
    Debug::msg("Active repository context", "PackageDetailsController", {DColor::Violet, repoName});

    if (repoName == SLACK_OTHERS)
        repoName.clear();

    selectedIsSlackBuild = isSlackBuild;

    if (isSlackBuild) {
        renderSlackBuildInfo(rowData, repoName, mirrorMap);
        detailsTab->setTabVisible(README_TAB_INDEX, true);
    } else {
        renderBinaryInfo(rowData, repoName, mirrorMap);
        selectedSbRepo.clear();
        selectedSbMirrorUrl.clear();
        selectedSbLocation.clear();
        selectedSbFiles.clear();
        clearReadmeView();
        if (detailsTab->currentIndex() == README_TAB_INDEX)
            detailsTab->setCurrentIndex(INFO_TAB_INDEX);
        detailsTab->setTabVisible(README_TAB_INDEX, false);
    }

    if (activeFileSignature != (selectedPkgName + u'-' + selectedPkgVersion))
        activeFileSignature.clear();

    if (detailsTab->currentIndex() == FILES_TAB_INDEX) {
        updateFileList();
    } else {
        fileModel->setStringList({});
        detailsTab->setTabText(FILES_TAB_INDEX, tr("Files"));
    }

    if (isSlackBuild) {
        const QString readmeSig = selectedSbRepo + u'|' + selectedPkgName + u'|' + selectedPkgVersion;
        if (activeReadmeSignature != readmeSig)
            clearReadmeView();

        if (detailsTab->currentIndex() == README_TAB_INDEX)
            updateReadme();
    }
}

/**
 * @brief Lazily loads installed files into the Files list model when the Files tab is active.
 */
void PackageDetailsController::updateFileList() {
    if (!selectedPkgInstalled || selectedPkgName.isEmpty()) {
        fileModel->setStringList({});
        detailsTab->setTabText(FILES_TAB_INDEX, tr("Files"));
        activeFileSignature.clear();
        return;
    }

    const QString signature = selectedPkgName + u'-' + selectedPkgVersion;
    if (activeFileSignature == signature)
        return;

    activeFileSignature = signature;
    const QStringList files = Packages::listPackageFiles(selectedPkgName, selectedPkgVersion);
    fileModel->setStringList(files);
    detailsTab->setTabText(FILES_TAB_INDEX, tr("Files") + QStringLiteral(" (%1)").arg(files.size()));
}

/**
 * @brief Cancels pending README fetches and resets the README combo and text view.
 */
void PackageDetailsController::clearReadmeView() {
    latestReadmeReqId->fetch_add(1, std::memory_order_relaxed);
    activeReadmeSignature.clear();
    currentReadmeEntries.clear();

    const QSignalBlocker blocker(readmeCombo);
    readmeCombo->clear();
    readmeCombo->setVisible(false);
    readmeText->clear();
}

/**
 * @brief Lazily resolves and downloads all README* files for the active SlackBuild on a worker thread.
 */
void PackageDetailsController::updateReadme() {
    if (!selectedIsSlackBuild || selectedPkgName.isEmpty()) {
        clearReadmeView();
        return;
    }

    const QString signature = selectedSbRepo + u'|' + selectedPkgName + u'|' + selectedPkgVersion;
    if (activeReadmeSignature == signature)
        return;

    clearReadmeView();

    const QStringList readmeFiles = extractReadmeFiles(selectedSbFiles);
    if (readmeFiles.isEmpty()) {
        activeReadmeSignature = signature;
        readmeText->setPlainText(tr("No README available for this SlackBuild."));
        return;
    }

    readmeText->setPlainText(tr("Loading README..."));

    const quint64 reqId = latestReadmeReqId->fetch_add(1, std::memory_order_relaxed) + 1;
    const auto reqToken = latestReadmeReqId;
    const QString pkgName = selectedPkgName;
    const QString repoName = selectedSbRepo;
    const QString folderUrl = buildSlackBuildFolderUrl(selectedSbMirrorUrl, selectedSbLocation);
    const QString cacheDir = !LOCAL_CACHE.isEmpty()
                                 ? QStringLiteral("%1/%2/%3/").arg(LOCAL_CACHE, repoName, pkgName)
                                 : QString{};

    auto future = QtConcurrent::run(
        [reqId, reqToken, signature, pkgName, folderUrl, cacheDir, readmeFiles]() -> ReadmeFetchResult {
            ReadmeFetchResult result;
            result.requestId = reqId;
            result.signature = signature;

            auto isStale = [&reqToken, reqId] {
                return reqId != reqToken->load(std::memory_order_relaxed);
            };

            if (!cacheDir.isEmpty())
                (void) QDir().mkpath(cacheDir);

            QNetworkAccessManager nam;

            for (const QString &fileName: readmeFiles) {
                if (isStale())
                    return result;

                QString content;
                const QString localBuildPath = KLASS_SLACKBUILDS + pkgName + u'/' + fileName;
                if (readTextFile(localBuildPath, content)) {
                    result.entries.append({fileName, std::move(content)});
                    continue;
                }

                const QString cachePath = !cacheDir.isEmpty() ? (cacheDir + fileName) : QString{};
                if (!cachePath.isEmpty() && readTextFile(cachePath, content)) {
                    result.entries.append({fileName, std::move(content)});
                    continue;
                }

                const QUrl fileUrl(folderUrl + fileName);
                const auto res = Utils::download(fileUrl, cachePath, {}, isStale, &nam);
                if (isStale())
                    return result;

                if (res.success) {
                    if (!cachePath.isEmpty() && readTextFile(cachePath, content))
                        result.entries.append({fileName, std::move(content)});
                    else
                        result.entries.append({fileName, QString::fromUtf8(res.data)});
                    continue;
                }

                if (Utils::isNetworkError(res.error)) {
                    result.hadNetworkError = true;
                    const QString reason = !res.errorString.isEmpty()
                                               ? res.errorString
                                               : QStringLiteral("Network error (%1)").arg(static_cast<int>(res.error));
                    result.entries.append({fileName, reason});
                    break;
                }

                result.entries.append({fileName, tr("Failed to download README.")});
            }

            return result;
        });

    readmeWatcher->setFuture(future);
}

/**
 * @brief Displays fetched README contents once the worker thread completes.
 */
void PackageDetailsController::onReadmeLoaded() {
    const ReadmeFetchResult res = readmeWatcher->result();
    if (res.requestId != latestReadmeReqId->load(std::memory_order_relaxed))
        return;

    currentReadmeEntries = res.entries;
    activeReadmeSignature = res.hadNetworkError ? QString{} : res.signature;

    if (currentReadmeEntries.isEmpty()) {
        readmeCombo->setVisible(false);
        readmeText->setPlainText(tr("No README available for this SlackBuild."));
        return;
    }

    {
        const QSignalBlocker blocker(readmeCombo);
        readmeCombo->clear();
        for (const auto &[fileName, content]: std::as_const(currentReadmeEntries))
            readmeCombo->addItem(fileName);
        readmeCombo->setCurrentIndex(0);
        readmeCombo->setVisible(currentReadmeEntries.size() > 1);
    }

    readmeText->setPlainText(currentReadmeEntries.at(0).second);
}

/**
 * @brief Switches displayed README content when the user selects another file in the combo box.
 * @param index Selected entry index inside currentReadmeEntries.
 */
void PackageDetailsController::onReadmeSelectionChanged(const int index) const {
    if (index < 0 || index >= currentReadmeEntries.size())
        return;

    readmeText->setPlainText(currentReadmeEntries.at(index).second);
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
    selectedSbRepo = repoName;
    selectedSbMirrorUrl = mirrorUrl;
    selectedSbLocation = sb.location;
    selectedSbFiles = sb.files;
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
