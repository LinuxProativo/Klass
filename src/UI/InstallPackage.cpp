/**
 * @file InstallPackage.cpp
 * @brief Implementation of standalone Slackware package inspection, repository mapping, and dependency search.
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontInfo>
#include <QPalette>
#include <QRegularExpression>
#include <QStringTokenizer>

#include <archive.h>
#include <archive_entry.h>

#include <InstallPackage.hpp>
#include <Mirrors.hpp>
#include <Packages.hpp>
#include <RepoUtils.hpp>
#include <RepositoryTabUtils.hpp>
#include <SlackwareDefines.hpp>
#include <Utils.hpp>

namespace InstallPackage {
    /**
     * @brief Searches a specific repository database in /var/lib/klass/database/<repo>/ for a package.
     * @param repoName Name of the repository to search.
     * @param pkgName Base name of the package.
     * @param outVer Output string populated with the found package version.
     * @return True if the package was found in the repository database.
     */
    bool PackageAnalyzerWorker::findPackageInRepo(const QString &repoName, const QString &pkgName, QString &outVer) {
        const QString dbDir = KLASS_DATABASE + repoName + u'/';
        const QString txtPath = dbDir + QStringLiteral("PACKAGES.TXT");
        const QString gzPath = dbDir + QStringLiteral("PACKAGES.TXT.gz");

        QString content;
        if (QFile::exists(gzPath))
            content = Utils::readGzipFile(gzPath);
        else if (QFile::exists(txtPath)) {
            if (QFile f(txtPath); f.open(QIODevice::ReadOnly))
                content = QString::fromUtf8(f.readAll());
        }

        if (content.isEmpty())
            return false;

        for (const auto lineToken: QStringTokenizer(content, u'\n')) {
            const QStringView line = lineToken.trimmed();
            if (!line.startsWith(u"PACKAGE NAME:"))
                continue;

            const QStringView rawPkg = RepoUtils::stripPackageExtension(line.mid(13).trimmed());
            QString pName, pVer;
            if (Packages::splitPackageParts(rawPkg, pName, pVer) && pName == pkgName) {
                outVer = pVer;
                return true;
            }
        }

        return false;
    }

    /**
     * @brief Searches a repository database for PACKAGE REQUIRED entries of a given package.
     * @param repoName Name of the repository database directory to inspect.
     * @param pkgName Base name of the target package.
     * @param pkgVersion Full version string of the target package for exact matching preference.
     * @param outFoundPkg Output flag set to true if the package name was found in this repository.
     * @return List of parsed dependency package names, or empty if none found.
     */
    QStringList PackageAnalyzerWorker::findPackageDepsInRepo(const QString &repoName, const QString &pkgName,
                                                             const QString &pkgVersion, bool &outFoundPkg) {
        outFoundPkg = false;

        const QString dbDir = KLASS_DATABASE + repoName + u'/';
        const QString txtPath = dbDir + QStringLiteral("PACKAGES.TXT");
        const QString gzPath = dbDir + QStringLiteral("PACKAGES.TXT.gz");

        QString content;
        if (QFile::exists(gzPath))
            content = Utils::readGzipFile(gzPath);
        else if (QFile::exists(txtPath)) {
            if (QFile f(txtPath); f.open(QIODevice::ReadOnly))
                content = QString::fromUtf8(f.readAll());
        }

        if (content.isEmpty())
            return {};

        static const QRegularExpression depSep(QStringLiteral("[\\s|,>=<]+"));
        QStringList fallbackDeps;
        bool inTargetPkg = false;
        bool isExactVersion = false;

        for (const auto lineToken: QStringTokenizer(content, u'\n')) {
            const QStringView line = lineToken.trimmed();

            if (line.startsWith(u"PACKAGE NAME:")) {
                inTargetPkg = false;
                isExactVersion = false;

                const QStringView rawPkg = RepoUtils::stripPackageExtension(line.mid(13).trimmed());
                if (QString pName, pVer; Packages::splitPackageParts(rawPkg, pName, pVer) && pName == pkgName) {
                    inTargetPkg = true;
                    outFoundPkg = true;
                    isExactVersion = (pVer == pkgVersion);
                }
                continue;
            }

            if (!inTargetPkg)
                continue;

            if (line.isEmpty()) {
                inTargetPkg = false;
                isExactVersion = false;
                continue;
            }

            if (line.startsWith(u"PACKAGE REQUIRED:")) {
                const QString reqStr = line.mid(17).trimmed().toString();
                QStringList deps;
                for (const QString &rawDep: reqStr.split(u',', Qt::SkipEmptyParts)) {
                    const QString depName = rawDep.trimmed().split(depSep, Qt::SkipEmptyParts).value(0).trimmed();
                    if (!depName.isEmpty() && !deps.contains(depName))
                        deps.append(depName);
                }

                if (isExactVersion)
                    return deps;

                if (fallbackDeps.isEmpty() && !deps.isEmpty())
                    fallbackDeps = deps;
            }
        }

        return fallbackDeps;
    }

    /**
     * @brief Analyzes package archive, maps repository, checks local system and searches repo for dependencies.
     * @param packageFilePath Absolute path to the Slackware package archive.
     */
    void PackageAnalyzerWorker::analyze(const QString &packageFilePath) {
        PackageMetadata meta = extractArchiveMetadata(packageFilePath);

        QString primaryRepo;
        meta.mappedRepository = resolveRepositoryForPackage(meta.name, meta.buildTag, primaryRepo);

        bool installed = false;
        QString installedVer;
        QList<DependencyResolution> toInstallList;
        QStringList unresolvableList;

        const QDir pkgDir(SLACK_PACKAGES);

        if (pkgDir.exists()) {
            const QStringList matches = pkgDir.entryList({meta.name + QStringLiteral("-*")}, QDir::Files);
            for (const QString &file: matches) {
                QString name, ver;
                if (Packages::splitPackageParts(file, name, ver) && name == meta.name) {
                    installed = true;
                    installedVer = ver;
                    break;
                }
            }
        }

        QStringList repoSearchOrder;

        if (const auto [officialUrl, country] = Mirrors::activeOne(); !officialUrl.isEmpty()) {
            repoSearchOrder << SLACK_PATCHES << SLACK_OFICIAL;
            const auto branches = Mirrors::loadOfficialBranches();
            if (branches.extra)
                repoSearchOrder << SLACK_EXTRA;
            if (branches.testing)
                repoSearchOrder << SLACK_TESTING;
            if (branches.pasture)
                repoSearchOrder << SLACK_PASTURE;
        }

        if (!primaryRepo.isEmpty() && !repoSearchOrder.contains(primaryRepo))
            repoSearchOrder << primaryRepo;

        for (const auto &entry: Mirrors::listActive()) {
            if (!repoSearchOrder.contains(entry.name))
                repoSearchOrder << entry.name;
        }

        if (!meta.hasSlackRequired && !primaryRepo.isEmpty()) {
            bool foundInPrimary = false;
            QStringList dbDeps = findPackageDepsInRepo(primaryRepo, meta.name, meta.version, foundInPrimary);

            if (dbDeps.isEmpty() && (!foundInPrimary || Utils::isOfficialRepo(primaryRepo))) {
                for (const QString &repoCandidate: repoSearchOrder) {
                    if (repoCandidate == primaryRepo)
                        continue;

                    bool foundInCandidate = false;
                    dbDeps = findPackageDepsInRepo(repoCandidate, meta.name, meta.version, foundInCandidate);
                    if (!dbDeps.isEmpty())
                        break;
                }
            }

            if (!dbDeps.isEmpty())
                meta.rawDependencies = dbDeps;
        }

        for (const QString &depName: meta.rawDependencies) {
            bool locallyInstalled = false;

            if (pkgDir.exists()) {
                const QStringList depMatches = pkgDir.entryList({depName + QStringLiteral("-*")}, QDir::Files);
                for (const QString &depFile: depMatches) {
                    QString dName, dVer;
                    if (Packages::splitPackageParts(depFile, dName, dVer) && dName == depName) {
                        locallyInstalled = true;
                        break;
                    }
                }
            }

            if (locallyInstalled)
                continue;

            bool foundInRepo = false;
            QString foundVer, foundRepo;

            for (const QString &repoCandidate: repoSearchOrder) {
                if (findPackageInRepo(repoCandidate, depName, foundVer)) {
                    foundInRepo = true;
                    foundRepo = repoCandidate;
                    break;
                }
            }

            if (foundInRepo) {
                DependencyResolution res;
                res.name = depName;
                res.version = foundVer;
                res.repo = foundRepo;
                res.isInstalled = false;
                res.isAvailableInRepo = true;
                toInstallList.append(res);
            } else {
                unresolvableList.append(depName);
            }
        }

        emit analysisFinished(meta, installed, installedVer, toInstallList, unresolvableList);
    }

    /**
     * @brief Fast archive inspection that stops reading as soon as the installation/ metadata is traversed.
     * @param filePath Absolute path to the package archive.
     * @return Extracted PackageMetadata record containing clean descriptions and dependencies.
     */
    PackageMetadata PackageAnalyzerWorker::extractArchiveMetadata(const QString &filePath) {
        PackageMetadata meta;

        const QFileInfo fileInfo(filePath);
        const QString fileName = fileInfo.fileName();
        const QStringView rawName = RepoUtils::stripPackageExtension(fileName);

        if (!Packages::splitPackageParts(rawName, meta.name, meta.version)) {
            meta.name = rawName.toString();
            meta.version = QStringLiteral("Unknown");
        }

        meta.buildTag = Utils::extractBuildTag(meta.version);

        archive *a = archive_read_new();
        archive_read_support_filter_all(a);
        archive_read_support_format_all(a);

        if (archive_read_open_filename(a, filePath.toLocal8Bit().constData(), 16384) != ARCHIVE_OK) {
            archive_read_free(a);
            return meta;
        }

        QString rawSlackDesc;
        QString rawSlackRequired;
        bool sawInstallDir = false;

        archive_entry *entry = nullptr;
        while (archive_read_next_header(a, &entry) == ARCHIVE_OK) {
            const QString entryPath = QString::fromUtf8(archive_entry_pathname(entry));
            const bool isInsideInstall = entryPath.startsWith(QLatin1String("install/")) ||
                                         entryPath.contains(QLatin1String("/install/"));

            if (isInsideInstall) {
                sawInstallDir = true;

                if (entryPath.endsWith(QLatin1String("slack-desc"))) {
                    const la_int64_t size = archive_entry_size(entry);
                    QByteArray buffer(size > 0 ? size : 16384, '\0');
                    const la_ssize_t bytesRead = archive_read_data(a, buffer.data(), buffer.size());
                    if (bytesRead > 0) {
                        buffer.resize(bytesRead);
                        rawSlackDesc = QString::fromUtf8(buffer);
                    }
                } else if (entryPath.endsWith(QLatin1String("slack-required"))) {
                    meta.hasSlackRequired = true;
                    const la_int64_t size = archive_entry_size(entry);
                    QByteArray buffer(size > 0 ? size : 8192, '\0');
                    const la_ssize_t bytesRead = archive_read_data(a, buffer.data(), buffer.size());
                    if (bytesRead > 0) {
                        buffer.resize(bytesRead);
                        rawSlackRequired = QString::fromUtf8(buffer);
                    }
                }
            } else if (sawInstallDir) {
                break;
            }
        }

        archive_read_close(a);
        archive_read_free(a);

        if (!rawSlackDesc.isEmpty()) {
            const QString prefix = meta.name + u':';
            QStringList cleanLines;

            for (const auto lineToken: QStringTokenizer(rawSlackDesc, u'\n')) {
                const QStringView trimmed = lineToken.trimmed();
                if (trimmed.isEmpty() || trimmed.startsWith(u'#') || trimmed.contains(u"|-----handy-ruler"))
                    continue;

                QString lineStr = lineToken.toString();
                if (lineStr.startsWith(prefix, Qt::CaseInsensitive))
                    lineStr = lineStr.mid(prefix.length());

                cleanLines.append(lineStr.trimmed());
            }

            while (!cleanLines.isEmpty() && cleanLines.first().isEmpty())
                cleanLines.removeFirst();

            meta.cleanDescription = cleanLines.join(u'\n');
            meta.isValid = true;
        }

        if (!rawSlackRequired.isEmpty()) {
            static const QRegularExpression depSep(QStringLiteral("[\\s|,>=<]+"));
            for (const auto lineToken: QStringTokenizer(rawSlackRequired, u'\n')) {
                const QString line = lineToken.trimmed().toString();
                if (line.isEmpty() || line.startsWith(u'#'))
                    continue;

                const QString depName = line.split(depSep, Qt::SkipEmptyParts).value(0).trimmed();

                if (!depName.isEmpty() && !meta.rawDependencies.contains(depName))
                    meta.rawDependencies.append(depName);
            }
        }

        return meta;
    }

    /**
     * @brief Matches package tag and name against all active databases configured in Klass.
     * @param packageName Base name of the package.
     * @param buildTag Build tag extracted from the package version.
     * @param outCleanRepoName Output clean repository identifier if resolved.
     * @return Mapped repository name, or with "(Not in database)" suffix, or "Unknown".
     */
    QString PackageAnalyzerWorker::resolveRepositoryForPackage(const QString &packageName,
                                                               const QString &buildTag,
                                                               QString &outCleanRepoName) {
        outCleanRepoName.clear();
        if (packageName.isEmpty())
            return tr("Unknown");

        QString cleanTag = buildTag;
        while (cleanTag.startsWith(u'_'))
            cleanTag = cleanTag.mid(1);
        cleanTag = cleanTag.trimmed();

        QStringList activeRepos;
        if (const auto [officialUrl, country] = Mirrors::activeOne(); !officialUrl.isEmpty()) {
            activeRepos << SLACK_OFICIAL << SLACK_PATCHES;
            const auto branches = Mirrors::loadOfficialBranches();
            if (branches.extra) activeRepos << SLACK_EXTRA;
            if (branches.testing) activeRepos << SLACK_TESTING;
            if (branches.pasture) activeRepos << SLACK_PASTURE;
        }

        for (const auto &entry: Mirrors::listActive())
            activeRepos << entry.name;

        QString tagMatchedRepo;
        QString nameMatchedOfficialRepo;

        for (const QString &repoName: activeRepos) {
            const QString dbDir = KLASS_DATABASE + repoName + u'/';
            const QString txtPath = dbDir + QStringLiteral("PACKAGES.TXT");
            const QString gzPath = dbDir + QStringLiteral("PACKAGES.TXT.gz");

            QString content;
            if (QFile::exists(gzPath))
                content = Utils::readGzipFile(gzPath);
            else if (QFile::exists(txtPath)) {
                if (QFile f(txtPath); f.open(QIODevice::ReadOnly))
                    content = QString::fromUtf8(f.readAll());
            }

            if (content.isEmpty())
                continue;

            bool repoHasTag = false;
            bool repoHasPackageName = false;

            for (const auto lineToken: QStringTokenizer(content, u'\n')) {
                const QStringView line = lineToken.trimmed();
                if (!line.startsWith(u"PACKAGE NAME:"))
                    continue;

                const QStringView rawPkg = RepoUtils::stripPackageExtension(line.mid(13).trimmed());
                QString pName, pVer;
                if (!Packages::splitPackageParts(rawPkg, pName, pVer))
                    continue;

                if (pName == packageName)
                    repoHasPackageName = true;

                if (!cleanTag.isEmpty() && !repoHasTag) {
                    QString pTag = Utils::extractBuildTag(pVer);
                    while (pTag.startsWith(u'_'))
                        pTag = pTag.mid(1);

                    if (pTag.compare(cleanTag, Qt::CaseInsensitive) == 0)
                        repoHasTag = true;
                }

                if (repoHasPackageName && (cleanTag.isEmpty() || repoHasTag))
                    break;
            }

            if (!cleanTag.isEmpty() && !repoHasTag) {
                if (repoName.contains(cleanTag, Qt::CaseInsensitive))
                    repoHasTag = true;
            }

            if (repoHasTag && repoHasPackageName) {
                outCleanRepoName = repoName;
                return repoName;
            }

            if (repoHasTag && tagMatchedRepo.isEmpty())
                tagMatchedRepo = repoName;

            if (repoHasPackageName && nameMatchedOfficialRepo.isEmpty() && Utils::isOfficialRepo(repoName))
                nameMatchedOfficialRepo = repoName;
        }

        if (!tagMatchedRepo.isEmpty()) {
            outCleanRepoName = tagMatchedRepo;
            return QStringLiteral("%1 (%2)").arg(tagMatchedRepo, tr("Not in database"));
        }

        if (cleanTag.isEmpty() && !nameMatchedOfficialRepo.isEmpty()) {
            outCleanRepoName = nameMatchedOfficialRepo;
            return nameMatchedOfficialRepo;
        }

        return tr("Unknown");
    }

    /**
     * @brief Constructs the Installation dialog, initializes UI layout and background worker.
     * @param parent Optional parent widget.
     */
    Install::Install(QWidget *parent) : Dialog(parent, Qt::NonModal) {
        this->setWindowTitle(tr("Install Package"));
        this->setMinimumSize(800, 450);

        QFont baseFont = this->font();
        baseFont.setBold(true);
        baseFont.setPointSizeF(baseFont.pointSizeF() + 3.0);

        QFont boldSectionFont = baseFont;
        boldSectionFont.setBold(true);

        lblName = new QLabel(tr("Loading package..."), this);
        lblName->setFont(baseFont);

        lblStatusRight = new QLabel(this);
        lblStatusRight->setFont(baseFont);
        lblStatusRight->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto *headerTopLayout = new QHBoxLayout();
        headerTopLayout->setContentsMargins(0, 0, 0, 0);
        headerTopLayout->addWidget(lblName);
        headerTopLayout->addStretch();
        headerTopLayout->addWidget(lblStatusRight);

        lblVersionAndRepo = new QLabel(this);

        missingBox = new QWidget(this);
        auto *missingLayout = new QVBoxLayout(missingBox);
        missingLayout->setContentsMargins(0, 4, 0, 4);
        missingLayout->setSpacing(2);

        lblMissingTitle = new QLabel(tr("Missing packages (not in repositories):"), missingBox);
        lblMissingTitle->setFont(boldSectionFont);

        lblMissingList = new QLabel(missingBox);
        QPalette redPalette = lblMissingList->palette();
        redPalette.setColor(QPalette::WindowText, COLOR_RED);
        lblMissingList->setPalette(redPalette);

        missingLayout->addWidget(lblMissingTitle);
        missingLayout->addWidget(lblMissingList);
        missingBox->setVisible(false);

        toInstallBox = new QWidget(this);
        auto *toInstallLayout = new QVBoxLayout(toInstallBox);
        toInstallLayout->setContentsMargins(0, 4, 0, 4);
        toInstallLayout->setSpacing(2);

        lblToInstallTitle = new QLabel(tr("Dependencies to be installed:"), toInstallBox);
        lblToInstallTitle->setFont(boldSectionFont);

        lblToInstallList = new QLabel(toInstallBox);
        QPalette yellowPalette = lblToInstallList->palette();
        yellowPalette.setColor(QPalette::WindowText, COLOR_YELLOW);
        lblToInstallList->setPalette(yellowPalette);

        toInstallLayout->addWidget(lblToInstallTitle);
        toInstallLayout->addWidget(lblToInstallList);
        toInstallBox->setVisible(false);

        txtDescription = new QTextEdit(this);
        txtDescription->setReadOnly(true);
        txtDescription->setLineWrapMode(QTextEdit::WidgetWidth);
        txtDescription->setPlainText(tr("Reading package archive..."));

        btnAction = new QPushButton(tr("Install"), this);
        btnRemove = new QPushButton(tr("Remove"), this);
        btnCancel = new QPushButton(tr("Cancel"), this);

        btnAction->setEnabled(false);
        btnRemove->setVisible(false);

        connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);

        auto *buttonLayout = new QHBoxLayout();
        buttonLayout->addStretch();
        buttonLayout->addWidget(btnAction);
        buttonLayout->addWidget(btnRemove);
        buttonLayout->addWidget(btnCancel);

        auto *mainLayout = new QVBoxLayout(this);
        mainLayout->addLayout(headerTopLayout);
        mainLayout->addWidget(lblVersionAndRepo);
        mainLayout->addSpacing(4);
        mainLayout->addWidget(missingBox);
        mainLayout->addWidget(toInstallBox);
        mainLayout->addWidget(txtDescription);
        mainLayout->addLayout(buttonLayout);

        worker = new PackageAnalyzerWorker();
        worker->moveToThread(&workerThread);
        connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
        connect(this, &Install::requestAnalysis, worker, &PackageAnalyzerWorker::analyze);
        connect(worker, &PackageAnalyzerWorker::analysisFinished, this, &Install::onAnalysisFinished);

        workerThread.start();
    }

    /**
     * @brief Destructor stopping background worker thread.
     */
    Install::~Install() {
        workerThread.quit();
        workerThread.wait();
    }

    /**
     * @brief Sets the package path and dispatches analysis to the worker thread.
     * @param packageFilePath Absolute path to the package archive.
     */
    void Install::setPackage(const QString &packageFilePath) {
        currentPackagePath = packageFilePath;
        this->setWindowTitle(tr("Package") + QStringLiteral(": %1").arg(QFileInfo(packageFilePath).fileName()));
        emit requestAnalysis(packageFilePath);
    }

    /**
     * @brief Receives analysis results from background thread and updates the UI state.
     * @param meta Parsed package metadata.
     * @param installed True if package name exists in installed packages.
     * @param installedVer Installed version string if present.
     * @param toInstallDeps Dependencies located in repositories ready for installation.
     * @param unresolvableDeps Required dependencies that could not be found anywhere.
     */
    void Install::onAnalysisFinished(const PackageMetadata &meta, const bool installed, const QString &installedVer,
                                     const QList<DependencyResolution> &toInstallDeps,
                                     const QStringList &unresolvableDeps) {
        metadata = meta;
        isInstalled = installed;
        installedVersion = installedVer;
        dependenciesToInstall = toInstallDeps;
        unresolvableDependencies = unresolvableDeps;

        lblName->setText(metadata.name);

        const bool hasDifferentInstalledVer = isInstalled && !installedVersion.isEmpty() &&
                                              installedVersion != metadata.version;
        const QString versionDisplay = hasDifferentInstalledVer
                                           ? QStringLiteral("%1 ⟶ %2").arg(installedVersion, metadata.version)
                                           : metadata.version;

        lblVersionAndRepo->setText(tr("Version") + QStringLiteral(": %1   |   ").arg(versionDisplay) +
                                   tr("Repository") + QStringLiteral(": %2").arg(metadata.mappedRepository));

        QPalette statusPal = lblStatusRight->palette();

        if (!unresolvableDependencies.isEmpty()) {
            statusPal.setColor(QPalette::WindowText, COLOR_RED);
            lblStatusRight->setPalette(statusPal);
            lblStatusRight->setText(tr("Missing dependencies"));
        } else if (!isInstalled) {
            statusPal.setColor(QPalette::WindowText, COLOR_YELLOW);
            lblStatusRight->setPalette(statusPal);
            lblStatusRight->setText(tr("Not installed"));
        } else if (installedVersion == metadata.version) {
            statusPal.setColor(QPalette::WindowText, COLOR_GREEN);
            lblStatusRight->setPalette(statusPal);
            lblStatusRight->setText(tr("Installed"));
        } else if (RepositoryTabUtils::isVersionNewer(installedVersion, metadata.version)) {
            statusPal.setColor(QPalette::WindowText, COLOR_YELLOW);
            lblStatusRight->setPalette(statusPal);
            lblStatusRight->setText(tr("Outdated"));
        } else {
            statusPal.setColor(QPalette::WindowText, COLOR_BLUE);
            lblStatusRight->setPalette(statusPal);
            lblStatusRight->setText(tr("Updatable"));
        }

        if (isInstalled) {
            btnRemove->setVisible(true);

            if (installedVersion == metadata.version) {
                btnAction->setText(tr("Reinstall"));
            } else if (RepositoryTabUtils::isVersionNewer(installedVersion, metadata.version)) {
                btnAction->setText(tr("Downgrade"));
            } else {
                btnAction->setText(tr("Upgrade"));
            }
        } else {
            btnAction->setText(tr("Install"));
            btnRemove->setVisible(false);
        }

        txtDescription->setPlainText(metadata.cleanDescription.isEmpty()
                                         ? tr("No description available.")
                                         : metadata.cleanDescription);

        if (!unresolvableDependencies.isEmpty()) {
            QStringList formattedMissing;
            formattedMissing.reserve(unresolvableDependencies.size());

            for (const QString &dep: unresolvableDependencies)
                formattedMissing.append(QStringLiteral("  • ") + dep);

            lblMissingList->setText(formattedMissing.join(u'\n'));
            missingBox->setVisible(true);
            btnAction->setEnabled(false);
        } else {
            missingBox->setVisible(false);
            btnAction->setEnabled(true);
        }

        if (!dependenciesToInstall.isEmpty()) {
            QStringList formattedToInstall;
            formattedToInstall.reserve(dependenciesToInstall.size());

            for (const auto &dep: dependenciesToInstall)
                formattedToInstall.append(QStringLiteral("  • %1 (%2)").arg(dep.name, dep.repo));

            lblToInstallList->setText(formattedToInstall.join(u'\n'));
            toInstallBox->setVisible(true);
        } else {
            toInstallBox->setVisible(false);
        }
    }
}
