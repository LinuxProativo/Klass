/**
 * @file Packages.cpp
 * @brief Implementation of the Packages class for managing remote and local Slackware packages.
 */

#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QStringView>

#include <Debug.hpp>
#include <Mirrors.hpp>
#include <Packages.hpp>
#include <RepoUtils.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

/**
 * @brief Constructs the Packages manager and optionally triggers initial catalog load.
 * @param object Parent QObject.
 * @param autoLoad True to load packages immediately, false to defer loading.
 */
Packages::Packages(QObject *object, const bool autoLoad) : QObject(object) {
    if (autoLoad)
        loadPackages();
}

/**
 * @brief Fast O(1) package name and version splitter from a canonical Slackware package string.
 * @details Format expected: name-version-arch-build (e.g. "aaa_base-15.0-x86_64-1").
 * @param rawName The raw package filename without archive extensions.
 * @param outName Output reference receiving the extracted base package name.
 * @param outVersion Output reference receiving the version string (version-arch-build).
 * @return True if the string matches Slackware delimiter formatting.
 */
bool Packages::splitPackageParts(const QStringView rawName, QString &outName, QString &outVersion) {
    const int lastDash = static_cast<int>(rawName.lastIndexOf(u'-'));
    if (lastDash <= 0) return false;

    const int archDash = static_cast<int>(rawName.lastIndexOf(u'-', lastDash - 1));
    if (archDash <= 0) return false;

    const int verDash = static_cast<int>(rawName.lastIndexOf(u'-', archDash - 1));
    if (verDash <= 0) return false;

    outName = rawName.left(verDash).toString();
    outVersion = QStringLiteral("%1-%2-%3")
            .arg(rawName.mid(verDash + 1, archDash - verDash - 1).toString(),
                 rawName.mid(archDash + 1, lastDash - archDash - 1).toString(),
                 rawName.mid(lastDash + 1).toString());
    return true;
}

/**
 * @brief Streams and parses compressed or plain CHECKSUMS.md5 files without holding the full buffer in RAM.
 * @param repoPath Absolute filesystem path of the repository containing checksum files.
 * @param cancel Optional atomic cancellation flag.
 * @return A QHash mapping relative package filenames to their ChecksumEntry records.
 */
QHash<QString, ChecksumEntry> Packages::parseRepoChecksums(const QString &repoPath,
                                                            const std::atomic<bool> *cancel) {
    const QString gzPath = repoPath + QStringLiteral("CHECKSUMS.md5.gz");
    const QString txtPath = repoPath + QStringLiteral("CHECKSUMS.md5");
    const bool hasGz = QFile::exists(gzPath);
    const bool hasTxt = !hasGz && QFile::exists(txtPath);

    if (!hasGz && !hasTxt)
        return {};

    const qint64 estimatedBytes = hasGz ? QFileInfo(gzPath).size() * 6 : QFileInfo(txtPath).size();
    QHash<QString, ChecksumEntry> result;
    result.reserve(qBound(64, static_cast<int>(estimatedBytes / 80), 16000));

    auto processLine = [&](const QString &line) -> bool {
        if (cancel && cancel->load(std::memory_order_relaxed))
            return false;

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

        const bool isPkg = RepoUtils::isPackageArchive(pathView);
        const bool isAsc = pathView.endsWith(u".asc");

        if (!isPkg && !isAsc)
            return true;

        const int lastSlash = static_cast<int>(pathView.lastIndexOf(u'/'));
        const QStringView keyView = (lastSlash != -1) ? pathView.mid(lastSlash + 1) : pathView;

        result.insert(keyView.toString(), {trimmed.left(32).toString(), pathView.toString()});
        return true;
    };

    if (hasGz) {
        Utils::forEachGzipLine(gzPath, processLine);
    } else if (QFile file(txtPath); file.open(QIODevice::ReadOnly)) {
        while (!file.atEnd()) {
            if (!processLine(QString::fromUtf8(file.readLine())))
                break;
        }
    }

    if (cancel && cancel->load(std::memory_order_relaxed))
        return {};

    result.squeeze();
    return result;
}

/**
 * @brief Instantly retrieves the MD5 and relative path of a package from RAM.
 * @param repo Name of the repository directory.
 * @param package Name of the package.
 * @param version Complete version string.
 * @param format Requested file format extension to find.
 * @return Structure containing the MD5 and path.
 */
ChecksumEntry Packages::getChecksumEntry(const QString &repo, const QString &package,
                                         const QString &version, const FileFormat format) const {
    const auto repoIt = checksumCache.find(repo);
    if (repoIt == checksumCache.end())
        return ChecksumEntry{};

    const auto &repoCache = repoIt.value();
    const QString baseKey = package + u'-' + version;

    auto findChecksum = [&](const std::initializer_list<const char *> &extensions) -> ChecksumEntry {
        for (const char *ext: extensions) {
            if (const auto it = repoCache.find(baseKey + QString::fromLatin1(ext)); it != repoCache.end())
                return it.value();
        }
        return ChecksumEntry{};
    };

    if (format == FileFormat::Package)
        return findChecksum({".txz", ".tgz", ".tlz", ".tbz"});

    if (format == FileFormat::Asc)
        return findChecksum({".txz.asc", ".tgz.asc", ".tlz.asc", ".tbz.asc"});

    return ChecksumEntry{};
}

/**
 * @brief Instantly accesses metadata for a specific package from RAM.
 * @param repo Name of the repository directory.
 * @param package Name of the package.
 * @param version Complete version string.
 * @return Structure containing metadata or empty fields if not matched.
 */
PkgInfo Packages::getPackageInfo(const QString &repo, const QString &package, const QString &version) const {
    if (!repo.isEmpty() && repo != SLACK_OTHERS) {
        if (const auto it = availableCache.constFind(repo); it != availableCache.constEnd()) {
            for (const auto &pkg: it.value().packages) {
                if (pkg.name == package && pkg.version == version)
                    return pkg;
            }
        }
    }

    for (const auto &pkg: orphanCache) {
        if (pkg.name == package && pkg.version == version)
            return pkg;
    }

    if (repo.isEmpty()) {
        for (const auto &repoData: availableCache) {
            for (const auto &pkg: repoData.packages) {
                if (pkg.name == package && pkg.version == version)
                    return pkg;
            }
        }
    }
    return PkgInfo{};
}

/**
 * @brief Parses CHECKSUMS.md5(.gz) for all specified repositories into a hash table.
 * @param repoNames List of repository directory names under KLASS_DATABASE.
 * @param cancel Optional atomic cancellation flag.
 * @return Map of repository name to its parsed checksum entries.
 */
QHash<QString, QHash<QString, ChecksumEntry> > Packages::loadAllChecksums(
    const QStringList &repoNames, const std::atomic<bool> *cancel) {
    QHash<QString, QHash<QString, ChecksumEntry> > result;
    result.reserve(repoNames.size());

    for (const QString &repoName: repoNames) {
        if (cancel && cancel->load(std::memory_order_relaxed))
            return {};

        const QString repoPath = KLASS_DATABASE + repoName + u'/';
        if (auto checksums = parseRepoChecksums(repoPath, cancel); !checksums.isEmpty())
            result.insert(repoName, std::move(checksums));
    }
    return result;
}

/**
 * @brief Scans and retrieves available packages from local system and active repositories.
 * @param withChecksums True to also parse CHECKSUMS.md5(.gz) synchronously; false to defer it.
 * @param cancel Optional atomic cancellation flag.
 */
void Packages::loadPackages(const bool withChecksums, const std::atomic<bool> *cancel) {
    availableCache.clear();
    checksumCache.clear();
    orphanCache.clear();
    installedNamesCache.clear();

    QHash<QString, QString> localPkgVersions, localPkgPaths;
    if (QDir(SLACK_PACKAGES).exists()) {
        QDirIterator itLocal(SLACK_PACKAGES, QDir::Files, QDirIterator::NoIteratorFlags);
        while (itLocal.hasNext()) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return;

            itLocal.next();
            QString pkgName, pkgVer;
            if (splitPackageParts(itLocal.fileName(), pkgName, pkgVer)) {
                localPkgVersions.insert(pkgName, pkgVer);
                localPkgPaths.insert(pkgName, itLocal.filePath());
                installedNamesCache.insert(pkgName);
            }
        }
    } else {
        Debug::msg("PkgTools Directory not Found", "Packages", {SLACK_PACKAGES, DColor::LightRed});
    }

    QSet<QString> packagesFoundInRepos;

    if (QDir(KLASS_DATABASE).exists()) {
        const Mirrors::MirrorEntry official = Mirrors::activeOne();
        const QList<Mirrors::MirrorPlusEntry> thirdPartyList = Mirrors::listActive();
        const auto branches = Mirrors::loadOfficialBranches();

        QMap<QString, QString> thirdPartyMap;
        for (const auto &entry: thirdPartyList)
            thirdPartyMap.insert(entry.name, entry.url);

        QSet<QString> activeRepos;
        if (!official.url.isEmpty()) {
            activeRepos.insert(SLACK_OFICIAL);
            activeRepos.insert(SLACK_PATCHES);
            if (branches.extra)
                activeRepos.insert(SLACK_EXTRA);
            if (branches.testing)
                activeRepos.insert(SLACK_TESTING);
            if (branches.pasture)
                activeRepos.insert(SLACK_PASTURE);
        }
        for (const auto &entry: thirdPartyList)
            activeRepos.insert(entry.name);

        QDirIterator itRepo(KLASS_DATABASE, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::NoIteratorFlags);

        while (itRepo.hasNext()) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return;

            itRepo.next();
            const QString repoName = itRepo.fileName();
            if (!activeRepos.contains(repoName))
                continue;

            const QString repoPath = itRepo.filePath() + u'/';
            if (withChecksums) {
                if (auto checksums = parseRepoChecksums(repoPath, cancel); !checksums.isEmpty())
                    checksumCache.insert(repoName, std::move(checksums));
            }

            if (cancel && cancel->load(std::memory_order_relaxed))
                return;

            QList<PkgInfo> packageList;
            bool hasCats{false};
            parseRepoPackages(repoPath, repoName, localPkgVersions, packagesFoundInRepos,
                              packageList, hasCats, cancel);

            if (cancel && cancel->load(std::memory_order_relaxed))
                return;

            if (packageList.isEmpty())
                continue;

            const QString resolvedUrl = SlackUtils::isOfficialRepo(repoName)
                                            ? SlackUtils::branchUrl(official.url, repoName)
                                            : thirdPartyMap.value(repoName, QString{});

            availableCache.insert(repoName, {hasCats, resolvedUrl, std::move(packageList)});
        }
    } else {
        Debug::msg("Base Directory not Found", "Packages", {KLASS_DATABASE, DColor::LightRed});
    }

    orphanCache.reserve(qMax(0, localPkgPaths.size() - packagesFoundInRepos.size()));
    for (auto it = localPkgPaths.constBegin(); it != localPkgPaths.constEnd(); ++it) {
        if (cancel && cancel->load(std::memory_order_relaxed))
            return;

        const QString &pkgName = it.key();

        if (packagesFoundInRepos.contains(pkgName))
            continue;

        PkgInfo pkg;
        pkg.isInstalled = true;
        pkg.name = pkgName;
        pkg.version = localPkgVersions.value(pkgName);
        pkg.repoName = SLACK_OTHERS;

        if (QFile file(it.value()); file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString descPrefix = pkg.name + u':';
            bool capturandoDesc = false;

            while (!file.atEnd()) {
                const QString lineStr = QString::fromUtf8(file.readLine());
                const QStringView line = QStringView(lineStr).trimmed();

                if (line.startsWith(u"FILE LIST:"))
                    break;

                if (line.startsWith(u"PACKAGE LOCATION:")) {
                    QStringView loc = RepoUtils::stripPackageExtension(line.mid(17).trimmed());
                    while (loc.endsWith(u'/'))
                        loc = loc.chopped(1);

                    const int lastSlash = static_cast<int>(loc.lastIndexOf(u'/'));
                    const QStringView folder = (lastSlash != -1) ? loc.mid(lastSlash + 1) : loc;
                    if (!folder.isEmpty() && folder != u"." && folder != u".." && !folder.contains(pkg.name))
                        pkg.category = folder.toString();
                } else if (line.startsWith(u"COMPRESSED PACKAGE SIZE:")) {
                    pkg.compressedSize = line.mid(24).trimmed().toString();
                } else if (line.startsWith(u"UNCOMPRESSED PACKAGE SIZE:")) {
                    pkg.uncompressedSize = line.mid(26).trimmed().toString();
                } else if (line.startsWith(u"PACKAGE DESCRIPTION:")) {
                    capturandoDesc = true;
                } else if (capturandoDesc) {
                    if (QStringView(lineStr).startsWith(descPrefix, Qt::CaseInsensitive)) {
                        RepoUtils::appendPkgDesc(lineStr, descPrefix, pkg.description, pkg.detailedDesc);
                    } else if (line.isEmpty() && !pkg.detailedDesc.isEmpty()) {
                        capturandoDesc = false;
                    }
                }
            }
            if (!pkg.detailedDesc.isEmpty())
                pkg.detailedDesc = pkg.detailedDesc.trimmed();
        }

        if (pkg.category.isEmpty())
            pkg.category = QStringLiteral("Packages");

        orphanCache.append(std::move(pkg));
    }
    orphanCache.squeeze();
}

/**
 * @brief Parses the installation log of a package and returns its installed files.
 * @param name The name of the package.
 * @param version The complete version string.
 * @return QStringList containing paths of installed files.
 */
QStringList Packages::listPackageFiles(const QString &name, const QString &version) {
    QStringList files;
    const QString logPath = SLACK_PACKAGES + name + u'-' + version;
    QFile logFile(logPath);

    if (!logFile.open(QIODevice::ReadOnly | QIODevice::Text))
        return files;

    QTextStream stream(&logFile);
    const QString prefixoDesc = name + u':';

    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        const QString trimmed = line.trimmed();

        if (trimmed.isEmpty() || trimmed.startsWith(prefixoDesc) || trimmed.contains(u':'))
            continue;

        if (!trimmed.endsWith(u'/'))
            files.append(line);
    }

    logFile.close();
    return files;
}

/**
 * @brief Streams and parses PACKAGES.TXT(.gz) directly into PkgInfo records without holding the raw file in RAM.
 * @param repoPath Absolute filesystem path to the repository directory (ending with '/').
 * @param repoName Repository identifier assigned to each parsed package.
 * @param localPkgVersions Map of locally installed package names to their version strings.
 * @param packagesFoundInRepos Output set populated with names of installed packages matched in the repository.
 * @param packageList Output list receiving the parsed PkgInfo entries.
 * @param outHasCats Output flag set to true if at least one package defines a category.
 * @param cancel Optional atomic cancellation flag to abort parsing early.
 */
void Packages::parseRepoPackages(const QString &repoPath, const QString &repoName,
                                 const QHash<QString, QString> &localPkgVersions,
                                 QSet<QString> &packagesFoundInRepos,
                                 QList<PkgInfo> &packageList, bool &outHasCats,
                                 const std::atomic<bool> *cancel) {
    const QString txtPath = repoPath + QStringLiteral("PACKAGES.TXT");
    const QString gzPath = repoPath + QStringLiteral("PACKAGES.TXT.gz");
    const bool hasGz = QFile::exists(gzPath);
    const bool hasTxt = !hasGz && QFile::exists(txtPath);

    outHasCats = false;
    if (!hasGz && !hasTxt)
        return;

    const qint64 estimatedBytes = hasGz ? QFileInfo(gzPath).size() * 6 : QFileInfo(txtPath).size();
    packageList.reserve(qBound(32, static_cast<int>(estimatedBytes / 450), 8000));

    PkgInfo currentPkg;
    QString currentDescPrefix;
    bool processPackage = false, captureDesc = false;

    auto finalizeCurrent = [&] {
        if (!processPackage)
            return;
        if (!currentPkg.detailedDesc.isEmpty())
            currentPkg.detailedDesc = currentPkg.detailedDesc.trimmed();
        if (currentPkg.category.isEmpty())
            currentPkg.category = QStringLiteral("Packages");
        else
            outHasCats = true;

        currentPkg.repoName = repoName;
        if (localPkgVersions.value(currentPkg.name) == currentPkg.version) {
            currentPkg.isInstalled = true;
            packagesFoundInRepos.insert(currentPkg.name);
        }

        packageList.append(std::move(currentPkg));
    };

    auto feedLine = [&](const QString &line) -> bool {
        if (cancel && cancel->load(std::memory_order_relaxed))
            return false;

        const QStringView trimmedLine = QStringView(line).trimmed();

        if (trimmedLine.startsWith(u"PACKAGE NAME:")) {
            finalizeCurrent();
            currentPkg = PkgInfo();
            captureDesc = false;

            const QStringView rawName = RepoUtils::stripPackageExtension(trimmedLine.mid(13).trimmed());
            processPackage = splitPackageParts(rawName, currentPkg.name, currentPkg.version);
            if (processPackage)
                currentDescPrefix = currentPkg.name + u':';
            return true;
        }

        if (!processPackage)
            return true;

        if (trimmedLine.startsWith(u"PACKAGE LOCATION:")) {
            QStringView loc = trimmedLine.mid(17).trimmed();
            while (loc.endsWith(u'/'))
                loc = loc.chopped(1);

            const int lastSlash = static_cast<int>(loc.lastIndexOf(u'/'));
            const QStringView cat = lastSlash != -1 ? loc.mid(lastSlash + 1) : loc;
            currentPkg.category = cat.isEmpty() || cat == u"." || cat == u".."
                                      ? QStringLiteral("Packages")
                                      : cat.toString();
        } else if (trimmedLine.startsWith(u"PACKAGE SIZE (compressed):")) {
            currentPkg.compressedSize = trimmedLine.mid(26).trimmed().toString();
        } else if (trimmedLine.startsWith(u"PACKAGE SIZE (uncompressed):")) {
            currentPkg.uncompressedSize = trimmedLine.mid(28).trimmed().toString();
        } else if (trimmedLine.startsWith(u"PACKAGE REQUIRED:")) {
            currentPkg.required = trimmedLine.mid(17).trimmed().toString();
        } else if (trimmedLine.startsWith(u"PACKAGE CONFLICTS:")) {
            currentPkg.conflicts = trimmedLine.mid(18).trimmed().toString();
        } else if (trimmedLine.startsWith(u"PACKAGE SUGGESTS:")) {
            currentPkg.suggests = trimmedLine.mid(17).trimmed().toString();
        } else if (line.startsWith(currentDescPrefix, Qt::CaseInsensitive)) {
            RepoUtils::appendPkgDesc(line, currentDescPrefix, currentPkg.description, currentPkg.detailedDesc);
            captureDesc = true;
        } else if (captureDesc && trimmedLine.isEmpty()) {
            captureDesc = false;
        }

        return true;
    };

    if (hasGz) {
        Utils::forEachGzipLine(gzPath, feedLine);
    } else if (QFile file(txtPath); file.open(QIODevice::ReadOnly)) {
        while (!file.atEnd()) {
            if (!feedLine(QString::fromUtf8(file.readLine())))
                break;
        }
    }

    if (cancel && cancel->load(std::memory_order_relaxed)) {
        packageList.clear();
        return;
    }

    finalizeCurrent();
    packageList.squeeze();
}
