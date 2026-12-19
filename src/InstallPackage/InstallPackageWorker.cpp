/**
 * @file InstallPackageWorker.cpp
 * @brief Implementation of background Slackware package inspection, repository mapping, and dependency resolution.
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QStringTokenizer>

#include <archive.h>
#include <archive_entry.h>

#include <InstallPackageWorker.hpp>
#include <Mirrors.hpp>
#include <Packages.hpp>
#include <RepoUtils.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

/**
 * @brief Reads PACKAGES.TXT.gz or PACKAGES.TXT from a repository database directory, using an optional per-analysis cache.
 * @param repoName Name of the repository directory under KLASS_DATABASE.
 * @param cache Optional transient cache active only during a single analyze() call.
 * @return Decompressed plain text content, or an empty string if unavailable.
 */
QString InstallPackageWorker::readRepoPackagesText(const QString &repoName, QHash<QString, QString> *cache) {
    if (cache) {
        if (const auto it = cache->constFind(repoName); it != cache->constEnd())
            return it.value();
    }

    QString content;
    const QString dbDir = KLASS_DATABASE + repoName + u'/';
    if (const QString gzPath = dbDir + QStringLiteral("PACKAGES.TXT.gz"); QFile::exists(gzPath)) {
        content = Utils::readGzipFile(gzPath);
    } else if (QFile f(dbDir + QStringLiteral("PACKAGES.TXT")); f.open(QIODevice::ReadOnly)) {
        content = QString::fromUtf8(f.readAll());
    }

    if (cache)
        cache->insert(repoName, content);

    return content;
}

/**
 * @brief Resolves download URLs, MD5 checksums, and categories for missing repository dependencies without keeping caches in RAM.
 * @param deps List of dependencies found in configured repositories.
 */
void InstallPackageWorker::resolveDependenciesDownloadInfo(QList<DependencyResolution> &deps) {
    if (deps.isEmpty())
        return;

    const Mirrors::MirrorEntry official = Mirrors::activeOne();
    QHash<QString, QString> thirdMirrorMap;
    for (const auto &entry: Mirrors::listActive())
        thirdMirrorMap.insert(entry.name, entry.url);

    QHash<QString, QList<int> > depsByRepo;
    for (int i = 0; i < deps.size(); ++i)
        depsByRepo[deps.at(i).repo].append(i);

    for (auto it = depsByRepo.constBegin(); it != depsByRepo.constEnd(); ++it) {
        const QString &repo = it.key();
        QString baseMirror = SlackUtils::isOfficialRepo(repo)
                                 ? Mirrors::branchUrl(official.url, repo)
                                 : thirdMirrorMap.value(repo);
        if (!baseMirror.isEmpty() && !baseMirror.endsWith(u'/'))
            baseMirror += u'/';

        QHash<QString, int> targetByBaseKey;
        for (const int idx: it.value()) {
            const auto &d = deps.at(idx);
            targetByBaseKey.insert(d.name + u'-' + d.version, idx);
        }

        const QString repoPath = KLASS_DATABASE + repo + u'/';
        const QString gzPath = repoPath + QStringLiteral("CHECKSUMS.md5.gz");
        const QString txtPath = repoPath + QStringLiteral("CHECKSUMS.md5");

        int remainingMatches = static_cast<int>(targetByBaseKey.size()) * 2;

        auto processLine = [&](const QString &line) -> bool {
            const QStringView trimmed = QStringView(line).trimmed();
            if (trimmed.size() < 35 || trimmed.at(32) != u' ')
                return true;

            qsizetype pathStart = 33;
            while (pathStart < trimmed.size() && trimmed.at(pathStart) == u' ')
                ++pathStart;

            if (pathStart >= trimmed.size())
                return true;

            QStringView pathView = trimmed.mid(pathStart);
            if (pathView.startsWith(QLatin1String("./")))
                pathView = pathView.mid(2);

            const bool isAsc = pathView.endsWith(u".asc");
            const QStringView withoutAsc = isAsc ? pathView.chopped(4) : pathView;
            if (!RepoUtils::isPackageArchive(withoutAsc))
                return true;

            const int lastSlash = static_cast<int>(withoutAsc.lastIndexOf(u'/'));
            const QStringView fileBase = RepoUtils::stripPackageExtension(
                lastSlash != -1 ? withoutAsc.mid(lastSlash + 1) : withoutAsc);

            if (const auto matchIt = targetByBaseKey.constFind(fileBase.toString());
                matchIt != targetByBaseKey.constEnd()) {
                DependencyResolution &dep = deps[matchIt.value()];
                const QString md5 = trimmed.left(32).toString();
                const QString relPath = pathView.toString();

                if (isAsc) {
                    dep.ascMd5 = md5;
                    dep.ascUrl = baseMirror + relPath;
                } else {
                    dep.md5 = md5;
                    dep.downloadUrl = baseMirror + relPath;
                    const int firstSlash = static_cast<int>(pathView.indexOf(u'/'));
                    dep.category = firstSlash != -1 ? pathView.left(firstSlash).toString() : QStringLiteral("Others");
                }

                if (--remainingMatches == 0)
                    return false;
            }
            return true;
        };

        if (QFile::exists(gzPath)) {
            Utils::forEachGzipLine(gzPath, processLine);
        } else if (QFile f(txtPath); f.open(QIODevice::ReadOnly)) {
            while (!f.atEnd()) {
                if (!processLine(QString::fromUtf8(f.readLine())))
                    break;
            }
        }
    }
}

/**
 * @brief Searches a specific repository database in /var/lib/klass/database/<repo>/ for a package.
 * @param repoName Name of the repository to search.
 * @param pkgName Base name of the package.
 * @param outVer Output string populated with the found package version.
 * @param cache Optional transient cache active only during a single analyze() call.
 * @return True if the package was found in the repository database.
 */
bool InstallPackageWorker::findPackageInRepo(const QString &repoName, const QString &pkgName,
                                             QString &outVer, QHash<QString, QString> *cache) {
    const QString content = readRepoPackagesText(repoName, cache);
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
 * @param outFoundPkg Optional output flag set to true if the package name was found in this repository.
 * @param cache Optional transient cache active only during a single analyze() call.
 * @return List of parsed dependency package names, or empty if none found.
 */
QStringList InstallPackageWorker::findPackageDepsInRepo(const QString &repoName, const QString &pkgName,
                                                        const QString &pkgVersion, bool *outFoundPkg,
                                                        QHash<QString, QString> *cache) {
    if (outFoundPkg)
        *outFoundPkg = false;

    const QString content = readRepoPackagesText(repoName, cache);
    if (content.isEmpty())
        return {};

    static const QRegularExpression depSep(QStringLiteral("[\\s|,>=<]+"));
    QStringList fallbackDeps;
    bool inTargetPkg = false, isExactVersion = false;

    for (const auto lineToken: QStringTokenizer(content, u'\n')) {
        const QStringView line = lineToken.trimmed();

        if (line.startsWith(u"PACKAGE NAME:")) {
            inTargetPkg = false;
            isExactVersion = false;

            const QStringView rawPkg = RepoUtils::stripPackageExtension(line.mid(13).trimmed());
            if (QString pName, pVer; Packages::splitPackageParts(rawPkg, pName, pVer) && pName == pkgName) {
                inTargetPkg = true;
                if (outFoundPkg)
                    *outFoundPkg = true;
                isExactVersion = pVer == pkgVersion;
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
void InstallPackageWorker::analyze(const QString &packageFilePath) {
    PackageMetadata meta = extractArchiveMetadata(packageFilePath);
    if (!meta.isValid) {
        emit analysisFinished(meta, false, {}, {}, {});
        return;
    }

    QHash<QString, QString> repoTextCache;

    QString primaryRepo;
    meta.mappedRepository = resolveRepositoryForPackage(meta.name, meta.buildTag, primaryRepo, &repoTextCache);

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
        QStringList dbDeps = findPackageDepsInRepo(primaryRepo, meta.name, meta.version, &foundInPrimary,
                                                   &repoTextCache);

        if (dbDeps.isEmpty() && (!foundInPrimary || SlackUtils::isOfficialRepo(primaryRepo))) {
            for (const QString &repoCandidate: repoSearchOrder) {
                if (repoCandidate == primaryRepo)
                    continue;

                dbDeps = findPackageDepsInRepo(repoCandidate, meta.name, meta.version, nullptr, &repoTextCache);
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
            if (findPackageInRepo(repoCandidate, depName, foundVer, &repoTextCache)) {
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
            toInstallList.append(res);
        } else {
            unresolvableList.append(depName);
        }
    }

    repoTextCache.clear();
    repoTextCache.squeeze();

    resolveDependenciesDownloadInfo(toInstallList);
    Utils::releaseFreeMemory();

    emit analysisFinished(meta, installed, installedVer, toInstallList, unresolvableList);
}

/**
 * @brief Fast archive inspection and validation that checks Slackware package structure and install/ metadata.
 * @param filePath Absolute path to the package archive.
 * @return Extracted PackageMetadata record with validation status, clean description, and dependencies.
 */
PackageMetadata InstallPackageWorker::extractArchiveMetadata(const QString &filePath) {
    PackageMetadata meta;

    const QFileInfo fileInfo(filePath);
    if (!fileInfo.exists() || !fileInfo.isFile() || !fileInfo.isReadable() || fileInfo.size() <= 0) {
        meta.validationError = tr("The selected file does not exist, is empty, or cannot be read.");
        return meta;
    }

    const QString fileName = fileInfo.fileName();
    if (!RepoUtils::isPackageArchive(fileName)) {
        meta.name = fileName;
        meta.validationError = tr("Unsupported file extension. Expected a Slackware package (.txz, .tgz, .tbz, .tlz).");
        return meta;
    }

    const QStringView rawName = RepoUtils::stripPackageExtension(fileName);
    if (!Packages::splitPackageParts(rawName, meta.name, meta.version)) {
        meta.name = rawName.toString();
        meta.version = QStringLiteral("Unknown");
        meta.validationError = tr("Invalid Slackware package filename format (expected name-version-arch-build).");
        return meta;
    }

    if (const QStringList verParts = meta.version.split(u'-');
        verParts.size() != 3 || verParts.at(0).isEmpty() || verParts.at(1).isEmpty() || verParts.at(2).isEmpty()) {
        meta.validationError = tr("Invalid Slackware package version, architecture, or build tag.");
        return meta;
    }

    meta.buildTag = Utils::extractBuildTag(meta.version);

    archive *a = archive_read_new();
    archive_read_support_filter_gzip(a);
    archive_read_support_filter_xz(a);
    archive_read_support_filter_bzip2(a);
    archive_read_support_filter_lzma(a);
    archive_read_support_format_tar(a);

    if (archive_read_open_filename(a, filePath.toLocal8Bit().constData(), 16384) != ARCHIVE_OK) {
        meta.validationError = tr("Invalid or corrupted package archive") +
                               QStringLiteral(": %1").arg(QString::fromUtf8(archive_error_string(a)));
        archive_read_free(a);
        return meta;
    }

    QString rawSlackDesc, rawSlackRequired;
    bool sawInstallDir = false;
    bool hasSlackDesc = false;
    bool archiveError = false;
    bool stoppedEarly = false;

    archive_entry *entry = nullptr;
    int r = ARCHIVE_OK;
    while ((r = archive_read_next_header(a, &entry)) == ARCHIVE_OK || r == ARCHIVE_WARN) {
        QString entryPath = QString::fromUtf8(archive_entry_pathname(entry));
        if (entryPath.startsWith(QLatin1String("./")))
            entryPath = entryPath.mid(2);

        if (entryPath.startsWith(QLatin1String("install/"))) {
            sawInstallDir = true;

            if (entryPath == QLatin1String("install/slack-desc") &&
                archive_entry_filetype(entry) == AE_IFREG) {
                hasSlackDesc = true;
                const la_int64_t size = qMin<la_int64_t>(archive_entry_size(entry), 1024 * 1024);
                if (size > 0) {
                    QByteArray buffer(size, '\0');
                    const la_ssize_t bytesRead = archive_read_data(a, buffer.data(), buffer.size());
                    if (bytesRead > 0) {
                        buffer.resize(bytesRead);
                        rawSlackDesc = QString::fromUtf8(buffer);
                    } else if (bytesRead < 0) {
                        archiveError = true;
                        break;
                    }
                }
            } else if (entryPath == QLatin1String("install/slack-required") &&
                       archive_entry_filetype(entry) == AE_IFREG) {
                meta.hasSlackRequired = true;
                const la_int64_t size = qMin<la_int64_t>(archive_entry_size(entry), 1024 * 1024);
                if (size > 0) {
                    QByteArray buffer(size, '\0');
                    const la_ssize_t bytesRead = archive_read_data(a, buffer.data(), buffer.size());
                    if (bytesRead > 0) {
                        buffer.resize(bytesRead);
                        rawSlackRequired = QString::fromUtf8(buffer);
                    }
                }
            }
        } else if (sawInstallDir) {
            stoppedEarly = true;
            break;
        }
    }

    if (!stoppedEarly && r != ARCHIVE_EOF)
        archiveError = true;

    const QString archiveErrStr = QString::fromUtf8(archive_error_string(a));
    archive_read_close(a);
    archive_read_free(a);

    if (archiveError) {
        meta.validationError = tr("Corrupted package archive") + QStringLiteral(": %1").arg(archiveErrStr);
        return meta;
    }

    if (!hasSlackDesc || rawSlackDesc.trimmed().isEmpty()) {
        meta.validationError = tr("Invalid Slackware package: missing or empty install/slack-desc.");
        return meta;
    }

    const QString prefix = meta.name + u':';
    bool hasMatchingDescPrefix = false;
    QStringList cleanLines;

    for (const auto lineToken: QStringTokenizer(rawSlackDesc, u'\n')) {
        const QStringView trimmed = lineToken.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(u'#') || trimmed.contains(u"|-----handy-ruler"))
            continue;

        QString lineStr = lineToken.toString();
        if (lineStr.startsWith(prefix, Qt::CaseInsensitive)) {
            hasMatchingDescPrefix = true;
            lineStr = lineStr.mid(prefix.length());
        }

        cleanLines.append(lineStr.trimmed());
    }

    if (!hasMatchingDescPrefix) {
        meta.validationError = tr("Invalid install/slack-desc: missing package description entries.");
        return meta;
    }

    while (!cleanLines.isEmpty() && cleanLines.first().isEmpty())
        cleanLines.removeFirst();

    meta.cleanDescription = cleanLines.join(u'\n');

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

    meta.isValid = true;
    return meta;
}

/**
 * @brief Matches package tag and name against all active databases configured in Klass.
 * @param packageName Base name of the package.
 * @param buildTag Build tag extracted from the package version.
 * @param outCleanRepoName Output clean repository identifier if resolved.
 * @param cache Optional transient cache active only during a single analyze() call.
 * @return Mapped repository name, or with "(Not in database)" suffix, or "Unknown".
 */
QString InstallPackageWorker::resolveRepositoryForPackage(const QString &packageName, const QString &buildTag,
                                                          QString &outCleanRepoName, QHash<QString, QString> *cache) {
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

        if (branches.extra)
            activeRepos << SLACK_EXTRA;
        if (branches.testing)
            activeRepos << SLACK_TESTING;
        if (branches.pasture)
            activeRepos << SLACK_PASTURE;
    }

    for (const auto &entry: Mirrors::listActive())
        activeRepos << entry.name;

    QString tagMatchedRepo, nameMatchedOfficialRepo;

    for (const QString &repoName: activeRepos) {
        const QString content = readRepoPackagesText(repoName, cache);
        if (content.isEmpty())
            continue;

        bool repoHasTag = false, repoHasPackageName = false;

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

        if (repoHasPackageName && nameMatchedOfficialRepo.isEmpty() && SlackUtils::isOfficialRepo(repoName))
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
