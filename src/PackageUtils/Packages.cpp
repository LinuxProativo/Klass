/**
 * @file Packages.cpp
 * @brief Implementation of the Packages class for managing remote and local Slackware packages and SlackBuilds.
 */

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QtConcurrent>

#include <Debug.hpp>
#include <Mirrors.hpp>
#include <Packages.hpp>
#include <RepoUtils.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

namespace {
    /**
     * @brief Extracts the upstream version segment from a Slackware "version-arch-build" string.
     * @param fullVer Full version string (e.g. "4.17-x86_64-1_SBo").
     * @return Upstream version view (e.g. "4.17"), or empty if malformed.
     */
    QStringView extractUpstreamVersion(const QString &fullVer) {
        const QStringView view(fullVer);
        const qsizetype lastDash = view.lastIndexOf(u'-');
        const qsizetype archDash = lastDash > 0 ? view.lastIndexOf(u'-', lastDash - 1) : -1;
        return archDash > 0 ? view.left(archDash) : QStringView{};
    }

    /**
     * @brief Parses an isolated slice of the in-memory PACKAGES.TXT buffer concurrently.
     * @param data Pointer to the beginning of the contiguous buffer.
     * @param start Zero-based start offset of this slice.
     * @param end Zero-based end offset of this slice.
     * @param repoName Name of the repository assigned to parsed packages.
     * @param localPkgVersions Map of locally installed package names to their versions.
     * @param outHasCats Output boolean flag set to true if a category is detected.
     * @param cancel Optional atomic cancellation flag.
     * @return List of parsed PkgInfo instances belonging to this chunk.
     */
    QList<PkgInfo> parseChunk(const char *data, const qsizetype start, const qsizetype end,
                              const QString &repoName,
                              const QHash<QString, QString> &localPkgVersions,
                              bool &outHasCats,
                              const std::atomic<bool> *cancel) {
        QList<PkgInfo> list;
        list.reserve(1024);

        PkgInfo currentPkg;
        QString currentDescPrefix;
        bool processPackage = false;
        bool captureDesc = false;

        auto finalizeCurrent = [&] {
            if (!processPackage) return;
            if (!currentPkg.detailedDesc.isEmpty())
                currentPkg.detailedDesc = currentPkg.detailedDesc.trimmed();
            if (currentPkg.category.isEmpty())
                currentPkg.category = QStringLiteral("Packages");
            else
                outHasCats = true;

            currentPkg.repoName = repoName;
            if (localPkgVersions.value(currentPkg.name) == currentPkg.version)
                currentPkg.isInstalled = true;

            list.append(std::move(currentPkg));
        };

        qsizetype pos = start;
        while (pos < end) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return {};

            const char *lineStart = data + pos;
            const auto *newLine = static_cast<const char *>(std::memchr(lineStart, '\n', end - pos));
            const qsizetype lineLen = newLine ? static_cast<qsizetype>(newLine - lineStart) : (end - pos);
            pos += lineLen + 1;

            QByteArrayView lineView(lineStart, lineLen);
            lineView = lineView.trimmed();

            if (lineView.startsWith("PACKAGE NAME:")) {
                finalizeCurrent();
                currentPkg = PkgInfo();
                captureDesc = false;

                const QByteArrayView rawNameBytes = lineView.mid(13).trimmed();
                const QString rawNameStr = QString::fromUtf8(rawNameBytes.constData(), rawNameBytes.size());
                const QStringView rawName = RepoUtils::stripPackageExtension(rawNameStr);

                processPackage = Packages::splitPackageParts(rawName, currentPkg.name, currentPkg.version);
                if (processPackage)
                    currentDescPrefix = currentPkg.name + u':';
                continue;
            }

            if (!processPackage)
                continue;

            if (lineView.startsWith("PACKAGE LOCATION:")) {
                const QByteArrayView locBytes = lineView.mid(17).trimmed();
                QString loc = QString::fromUtf8(locBytes.constData(), locBytes.size());
                while (loc.endsWith(u'/'))
                    loc = loc.chopped(1);

                const int lastSlash = static_cast<int>(loc.lastIndexOf(u'/'));
                const QString cat = lastSlash != -1 ? loc.mid(lastSlash + 1) : loc;
                currentPkg.category = cat.isEmpty() || cat == u"." || cat == u".."
                                          ? QStringLiteral("Packages")
                                          : cat;
            } else if (lineView.startsWith("PACKAGE SIZE (compressed):")) {
                const QByteArrayView sz = lineView.mid(26).trimmed();
                currentPkg.compressedSize = QString::fromUtf8(sz.constData(), sz.size());
            } else if (lineView.startsWith("PACKAGE SIZE (uncompressed):")) {
                const QByteArrayView sz = lineView.mid(28).trimmed();
                currentPkg.uncompressedSize = QString::fromUtf8(sz.constData(), sz.size());
            } else if (lineView.startsWith("PACKAGE REQUIRED:")) {
                const QByteArrayView req = lineView.mid(17).trimmed();
                currentPkg.required = QString::fromUtf8(req.constData(), req.size());
            } else if (lineView.startsWith("PACKAGE CONFLICTS:")) {
                const QByteArrayView conf = lineView.mid(18).trimmed();
                currentPkg.conflicts = QString::fromUtf8(conf.constData(), conf.size());
            } else if (lineView.startsWith("PACKAGE SUGGESTS:")) {
                const QByteArrayView sug = lineView.mid(17).trimmed();
                currentPkg.suggests = QString::fromUtf8(sug.constData(), sug.size());
            } else {
                const QString lineStr = QString::fromUtf8(lineView.constData(), lineView.size());
                if (lineStr.startsWith(currentDescPrefix, Qt::CaseInsensitive)) {
                    RepoUtils::appendPkgDesc(lineStr, currentDescPrefix, currentPkg.description,
                                             currentPkg.detailedDesc);
                    captureDesc = true;
                } else if (captureDesc && lineView.isEmpty()) {
                    captureDesc = false;
                }
            }
        }

        finalizeCurrent();
        return list;
    }

    /**
     * @brief Parses an isolated slice of the in-memory SLACKBUILDS.TXT buffer concurrently.
     * @param data Pointer to the beginning of the contiguous buffer.
     * @param start Zero-based start offset of this slice.
     * @param end Zero-based end offset of this slice.
     * @param repoName Name of the SlackBuild repository assigned to parsed entries.
     * @param expectedTag Expected build tag for matching installed packages (e.g. "_SBo").
     * @param localPkgVersions Map of locally installed package names to their versions.
     * @param packagesFoundInRepos Set of package names already matched in binary repositories.
     * @param outHasCats Output boolean flag set to true if a category is detected.
     * @param cancel Optional atomic cancellation flag.
     * @return List of parsed SlackBuildInfo instances belonging to this chunk.
     */
    QList<SlackBuildInfo> parseSlackBuildChunk(const char *data, const qsizetype start, const qsizetype end,
                                               const QString &repoName, const QString &expectedTag,
                                               const QHash<QString, QString> &localPkgVersions,
                                               const QSet<QString> &packagesFoundInRepos,
                                               bool &outHasCats, const std::atomic<bool> *cancel) {
        QList<SlackBuildInfo> list;
        list.reserve(1024);

        SlackBuildInfo currentSb;
        bool processItem = false;

        auto finalizeCurrent = [&] {
            if (!processItem) return;

            if (currentSb.category.isEmpty())
                currentSb.category = QStringLiteral("SlackBuilds");
            else
                outHasCats = true;

            currentSb.repoName = repoName;

            if (const auto it = localPkgVersions.constFind(currentSb.name); it != localPkgVersions.constEnd()) {
                const QString &installedVer = it.value();
                const QString installedTag = Utils::extractBuildTag(installedVer);
                bool tagMatches = false;

                if (!expectedTag.isEmpty()) {
                    tagMatches = installedTag.compare(expectedTag, Qt::CaseInsensitive) == 0 ||
                                 (!expectedTag.startsWith(u'_') &&
                                  installedTag.compare(u'_' + expectedTag, Qt::CaseInsensitive) == 0);
                } else {
                    tagMatches = !packagesFoundInRepos.contains(currentSb.name) &&
                                 extractUpstreamVersion(installedVer) == currentSb.version;
                }

                if (tagMatches) {
                    currentSb.isInstalled = true;
                    currentSb.installedVersion = installedVer;
                }
            }

            list.append(std::move(currentSb));
        };

        qsizetype pos = start;
        while (pos < end) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return {};

            const char *lineStart = data + pos;
            const auto *newLine = static_cast<const char *>(std::memchr(lineStart, '\n', end - pos));
            const qsizetype lineLen = newLine ? static_cast<qsizetype>(newLine - lineStart) : (end - pos);
            pos += lineLen + 1;

            QByteArrayView lineView(lineStart, lineLen);
            lineView = lineView.trimmed();

            if (lineView.startsWith("SLACKBUILD NAME:")) {
                finalizeCurrent();
                currentSb = SlackBuildInfo();
                const QByteArrayView val = lineView.mid(16).trimmed();
                currentSb.name = QString::fromUtf8(val.constData(), val.size());
                processItem = !currentSb.name.isEmpty();
                continue;
            }

            if (!processItem || lineView.isEmpty())
                continue;

            if (lineView.startsWith("SLACKBUILD LOCATION:")) {
                const QByteArrayView val = lineView.mid(20).trimmed();
                const QString loc = QString::fromUtf8(val.constData(), val.size());
                currentSb.location = loc;

                QString cleanLoc = loc;
                if (cleanLoc.startsWith(QLatin1String("./")))
                    cleanLoc = cleanLoc.mid(2);
                while (cleanLoc.endsWith(u'/'))
                    cleanLoc.chop(1);

                const int slashIdx = static_cast<int>(cleanLoc.indexOf(u'/'));
                const QString cat = slashIdx != -1 ? cleanLoc.left(slashIdx) : QString{};
                currentSb.category = (cat.isEmpty() || cat == u"." || cat == u"..")
                                         ? QStringLiteral("SlackBuilds")
                                         : cat;
            } else if (lineView.startsWith("SLACKBUILD FILES:")) {
                const QByteArrayView val = lineView.mid(17).trimmed();
                currentSb.files = QString::fromUtf8(val.constData(), val.size());
            } else if (lineView.startsWith("SLACKBUILD VERSION:")) {
                const QByteArrayView val = lineView.mid(19).trimmed();
                currentSb.version = QString::fromUtf8(val.constData(), val.size());
            } else if (lineView.startsWith("SLACKBUILD DOWNLOAD:")) {
                if (const QByteArrayView val = lineView.mid(20).trimmed();
                    val.compare(QByteArrayView("UNSUPPORTED"), Qt::CaseInsensitive) != 0) {
                    currentSb.download = QString::fromUtf8(val.constData(), val.size());
                    }
            } else if (lineView.startsWith("SLACKBUILD DOWNLOAD_x86_64:")) {
                if (const QByteArrayView val = lineView.mid(27).trimmed();
                    val.compare(QByteArrayView("UNSUPPORTED"), Qt::CaseInsensitive) != 0) {
                    currentSb.downloadX86_64 = QString::fromUtf8(val.constData(), val.size());
                    }
            } else if (lineView.startsWith("SLACKBUILD MD5SUM:")) {
                if (const QByteArrayView val = lineView.mid(18).trimmed();
                    val.compare(QByteArrayView("UNSUPPORTED"), Qt::CaseInsensitive) != 0) {
                    currentSb.md5sum = QString::fromUtf8(val.constData(), val.size());
                    }
            } else if (lineView.startsWith("SLACKBUILD MD5SUM_x86_64:")) {
                if (const QByteArrayView val = lineView.mid(25).trimmed();
                    val.compare(QByteArrayView("UNSUPPORTED"), Qt::CaseInsensitive) != 0) {
                    currentSb.md5sumX86_64 = QString::fromUtf8(val.constData(), val.size());
                    }
            } else if (lineView.startsWith("SLACKBUILD REQUIRES:")) {
                const QByteArrayView val = lineView.mid(20).trimmed();
                currentSb.required = QString::fromUtf8(val.constData(), val.size());
            } else if (lineView.startsWith("SLACKBUILD SHORT DESCRIPTION:")) {
                const QByteArrayView val = lineView.mid(29).trimmed();
                const QString shortDesc = QString::fromUtf8(val.constData(), val.size());
                currentSb.shortDesc = shortDesc;

                const int openParen = static_cast<int>(shortDesc.indexOf(u'('));
                const int closeParen = static_cast<int>(shortDesc.lastIndexOf(u')'));
                if (openParen != -1 && closeParen > openParen)
                    currentSb.description = shortDesc.mid(openParen + 1, closeParen - openParen - 1).trimmed();
                else
                    currentSb.description = shortDesc;
            }
        }

        finalizeCurrent();
        return list;
    }
}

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
 * @brief Parses compressed or plain CHECKSUMS.md5 files using in-memory byte views.
 * @param repoPath Absolute filesystem path of the repository containing checksum files.
 * @param cancel Optional atomic cancellation flag.
 * @return A QHash mapping relative package filenames to their ChecksumEntry records.
 */
QHash<QString, ChecksumEntry> Packages::parseRepoChecksums(const QString &repoPath,
                                                           const std::atomic<bool> *cancel) {
    const QString gzPath = repoPath + QStringLiteral("CHECKSUMS.md5.gz");
    const QString txtPath = repoPath + QStringLiteral("CHECKSUMS.md5");

    QByteArray content;
    if (QFile::exists(gzPath)) {
        content = Utils::decompressGzip(gzPath);
    } else if (QFile file(txtPath); file.open(QIODevice::ReadOnly)) {
        content = file.readAll();
    }

    if (content.isEmpty())
        return {};

    QHash<QString, ChecksumEntry> result;
    result.reserve(qBound(64, static_cast<int>(content.size() / 80), 16000));

    qsizetype start = 0;
    const qsizetype totalSize = content.size();

    while (start < totalSize) {
        if (cancel && cancel->load(std::memory_order_relaxed))
            return {};

        qsizetype end = content.indexOf('\n', start);
        if (end == -1)
            end = totalSize;

        QByteArrayView lineView(content.constData() + start, end - start);
        lineView = lineView.trimmed();
        start = end + 1;

        if (lineView.size() < 35 || lineView.at(32) != ' ')
            continue;

        qsizetype pathStart = 33;
        while (pathStart < lineView.size() && lineView.at(pathStart) == ' ')
            ++pathStart;

        if (pathStart >= lineView.size())
            continue;

        QByteArrayView pathView = lineView.mid(pathStart);
        if (pathView.startsWith("./"))
            pathView = pathView.mid(2);

        const QString pathStr = QString::fromUtf8(pathView.constData(), pathView.size());
        const bool isPkg = RepoUtils::isPackageArchive(pathStr);
        const bool isAsc = pathStr.endsWith(u".asc");

        if (!isPkg && !isAsc)
            continue;

        const int lastSlash = static_cast<int>(pathStr.lastIndexOf(u'/'));
        const QString key = (lastSlash != -1) ? pathStr.mid(lastSlash + 1) : pathStr;

        const QString md5 = QString::fromLatin1(lineView.first(32).constData(), 32);
        result.insert(key, {md5, pathStr});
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
 * @brief Instantly accesses metadata for a specific SlackBuild from RAM.
 * @param repo Name of the SlackBuild repository.
 * @param name SlackBuild name.
 * @param version SlackBuild repository version or installed full version string.
 * @return Structure containing SlackBuild metadata or empty fields if not matched.
 */
SlackBuildInfo Packages::getSlackBuildInfo(const QString &repo, const QString &name, const QString &version) const {
    if (!repo.isEmpty()) {
        if (const auto it = slackBuildCache.constFind(repo); it != slackBuildCache.constEnd()) {
            for (const auto &sb: it.value().slackBuilds) {
                if (sb.name == name && (sb.version == version || sb.installedVersion == version))
                    return sb;
            }
        }
    }
    return SlackBuildInfo{};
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
            result.insert(repoName, checksums);
    }
    return result;
}

/**
 * @brief Scans and retrieves available packages and SlackBuilds from local system and active repositories.
 * @param withChecksums True to also parse CHECKSUMS.md5(.gz) synchronously; false to defer it.
 * @param cancel Optional atomic cancellation flag.
 */
void Packages::loadPackages(const bool withChecksums, const std::atomic<bool> *cancel) {
    availableCache.clear();
    slackBuildCache.clear();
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
            const auto officialList = SlackUtils::officialRepos(branches.pasture, branches.testing, branches.extra);
            activeRepos.unite(QSet<QString>(officialList.begin(), officialList.end()));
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
                    checksumCache.insert(repoName, checksums);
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

    if (QDir(KLASS_SLACKBUILDS_DB).exists()) {
        QMap<QString, QPair<QString, QString> > sbMirrorMap;
        if (const QString sbUrl = Mirrors::activeSlackBuild(); !sbUrl.isEmpty())
            sbMirrorMap.insert(SLACKBUILD_OFFICIAL, {sbUrl, SLACKBUILD_OFFICIAL_TAG});

        for (const auto &entry: Mirrors::listActiveSlackBuilds())
            sbMirrorMap.insert(entry.name, {entry.url, entry.tag});

        QDirIterator itSb(KLASS_SLACKBUILDS_DB, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::NoIteratorFlags);

        while (itSb.hasNext()) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return;

            itSb.next();
            const QString repoName = itSb.fileName();
            if (!sbMirrorMap.contains(repoName))
                continue;

            const auto &[sbUrl, sbTag] = sbMirrorMap.value(repoName);
            const QString repoPath = itSb.filePath() + u'/';
            QList<SlackBuildInfo> sbList;
            bool hasCats{false};
            parseRepoSlackBuilds(repoPath, repoName, sbTag, localPkgVersions, packagesFoundInRepos,
                                 sbList, hasCats, cancel);

            if (cancel && cancel->load(std::memory_order_relaxed))
                return;

            if (sbList.isEmpty())
                continue;

            slackBuildCache.insert(repoName, {hasCats, sbUrl, std::move(sbList)});
        }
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
 * @brief Concurrent Map-Reduce parser that partitions PACKAGES.TXT into chunk boundaries across CPU cores.
 * @param repoPath Absolute filesystem path to the repository directory.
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
    const QString gzPath = repoPath + QStringLiteral("PACKAGES.TXT.gz");
    const QString txtPath = repoPath + QStringLiteral("PACKAGES.TXT");

    outHasCats = false;
    QByteArray content;

    if (QFile::exists(gzPath)) {
        content = Utils::decompressGzip(gzPath);
    } else if (QFile file(txtPath); file.open(QIODevice::ReadOnly)) {
        content = file.readAll();
    }

    if (content.isEmpty())
        return;

    const qsizetype totalSize = content.size();
    const int threadCount = qMax(1, QThread::idealThreadCount());

    if (threadCount <= 1 || totalSize < 65536) {
        packageList = parseChunk(content.constData(), 0, totalSize, repoName,
                                 localPkgVersions, outHasCats, cancel);
        for (const auto &pkg: packageList) {
            if (pkg.isInstalled)
                packagesFoundInRepos.insert(pkg.name);
        }
        return;
    }

    struct ChunkBoundary {
        qsizetype start{0};
        qsizetype end{0};
    };

    QVector<ChunkBoundary> boundaries;
    boundaries.reserve(threadCount);

    const qsizetype step = totalSize / threadCount;
    qsizetype currentStart = 0;

    for (int i = 0; i < threadCount; ++i) {
        if (i == threadCount - 1) {
            boundaries.append({currentStart, totalSize});
            break;
        }

        const qsizetype targetEnd = currentStart + step;
        const qsizetype found = content.indexOf("\nPACKAGE NAME:", targetEnd);
        if (found == -1 || found >= totalSize) {
            boundaries.append({currentStart, totalSize});
            break;
        }

        const qsizetype alignedEnd = found + 1;
        boundaries.append({currentStart, alignedEnd});
        currentStart = alignedEnd;
    }

    struct WorkerResult {
        QList<PkgInfo> pkgs;
        bool hasCats{false};
    };

    QList<QFuture<WorkerResult> > futures;
    futures.reserve(boundaries.size());

    const char *rawBuf = content.constData();

    for (const auto &b: boundaries) {
        futures.append(QtConcurrent::run([=, &localPkgVersions, &repoName]() -> WorkerResult {
            WorkerResult res;
            res.pkgs = parseChunk(rawBuf, b.start, b.end, repoName, localPkgVersions, res.hasCats, cancel);
            return res;
        }));
    }

    packageList.reserve(qBound(64, static_cast<int>(totalSize / 450), 12000));

    for (auto &f: futures) {
        WorkerResult res = f.result();
        if (res.hasCats)
            outHasCats = true;

        for (const auto &pkg: res.pkgs) {
            if (pkg.isInstalled)
                packagesFoundInRepos.insert(pkg.name);
        }

        packageList.append(std::move(res.pkgs));
    }
}

/**
 * @brief Concurrent Map-Reduce parser that partitions SLACKBUILDS.TXT into chunk boundaries across CPU cores.
 * @param repoPath Absolute filesystem path to the SlackBuild repository directory.
 * @param repoName Repository identifier assigned to each parsed SlackBuild.
 * @param expectedTag Expected build tag for matching installed packages (e.g. "_SBo").
 * @param localPkgVersions Map of locally installed package names to their version strings.
 * @param packagesFoundInRepos Set of package names already matched in binary repositories.
 * @param sbList Output list receiving the parsed SlackBuildInfo entries.
 * @param outHasCats Output flag set to true if at least one SlackBuild defines a category.
 * @param cancel Optional atomic cancellation flag to abort parsing early.
 */
void Packages::parseRepoSlackBuilds(const QString &repoPath, const QString &repoName, const QString &expectedTag,
                                    const QHash<QString, QString> &localPkgVersions,
                                    const QSet<QString> &packagesFoundInRepos,
                                    QList<SlackBuildInfo> &sbList, bool &outHasCats, const std::atomic<bool> *cancel) {
    const QString gzPath = repoPath + QStringLiteral("SLACKBUILDS.TXT.gz");
    const QString txtPath = repoPath + QStringLiteral("SLACKBUILDS.TXT");

    outHasCats = false;
    QByteArray content;

    if (QFile::exists(gzPath)) {
        content = Utils::decompressGzip(gzPath);
    } else if (QFile file(txtPath); file.open(QIODevice::ReadOnly)) {
        content = file.readAll();
    }

    if (content.isEmpty())
        return;

    const qsizetype totalSize = content.size();
    const int threadCount = qMax(1, QThread::idealThreadCount());

    if (threadCount <= 1 || totalSize < 65536) {
        sbList = parseSlackBuildChunk(content.constData(), 0, totalSize, repoName, expectedTag,
                                      localPkgVersions, packagesFoundInRepos, outHasCats, cancel);
        return;
    }

    struct ChunkBoundary {
        qsizetype start{0};
        qsizetype end{0};
    };

    QVector<ChunkBoundary> boundaries;
    boundaries.reserve(threadCount);

    const qsizetype step = totalSize / threadCount;
    qsizetype currentStart = 0;

    for (int i = 0; i < threadCount; ++i) {
        if (i == threadCount - 1) {
            boundaries.append({currentStart, totalSize});
            break;
        }

        const qsizetype targetEnd = currentStart + step;
        const qsizetype found = content.indexOf("\nSLACKBUILD NAME:", targetEnd);
        if (found == -1 || found >= totalSize) {
            boundaries.append({currentStart, totalSize});
            break;
        }

        const qsizetype alignedEnd = found + 1;
        boundaries.append({currentStart, alignedEnd});
        currentStart = alignedEnd;
    }

    struct WorkerResult {
        QList<SlackBuildInfo> items;
        bool hasCats{false};
    };

    QList<QFuture<WorkerResult> > futures;
    futures.reserve(boundaries.size());

    const char *rawBuf = content.constData();

    for (const auto &b: boundaries) {
        futures.append(QtConcurrent::run(
            [=, &localPkgVersions, &packagesFoundInRepos, &repoName, &expectedTag]() -> WorkerResult {
                WorkerResult res;
                res.items = parseSlackBuildChunk(rawBuf, b.start, b.end, repoName, expectedTag,
                                                 localPkgVersions, packagesFoundInRepos, res.hasCats, cancel);
                return res;
            }));
    }

    sbList.reserve(qBound(64, static_cast<int>(totalSize / 400), 12000));

    for (auto &f: futures) {
        WorkerResult res = f.result();
        if (res.hasCats)
            outHasCats = true;

        sbList.append(std::move(res.items));
    }
}
