/**
 * @file SlackBuilds.cpp
 * @brief Implementation of public SlackBuild parsing, loading, and lookup utilities.
 */

#include <QtConcurrent>

#include <cstring>

#include <Mirrors.hpp>
#include <SlackBuilds.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

namespace SlackBuilds {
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
     * @brief Extracts the category name from a SLACKBUILD LOCATION path (e.g. "./academic/FreeFem").
     * @param location Raw SLACKBUILD LOCATION value.
     * @return Category name, or "SlackBuilds" if none could be determined.
     */
    QString extractCategory(const QString &location) {
        QString cleanLoc = location;
        if (cleanLoc.startsWith(QLatin1String("./")))
            cleanLoc = cleanLoc.mid(2);
        while (cleanLoc.endsWith(u'/'))
            cleanLoc.chop(1);

        const int slashIdx = static_cast<int>(cleanLoc.indexOf(u'/'));
        const QString cat = slashIdx != -1 ? cleanLoc.left(slashIdx) : QString{};
        return (cat.isEmpty() || cat == u"." || cat == u"..")
                   ? QStringLiteral("SlackBuilds")
                   : cat;
    }

    /**
     * @brief Parses an isolated slice of an in-memory SLACKBUILDS.TXT buffer.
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
    QList<SlackBuildInfo> parseChunk(const char *data, const qsizetype start, const qsizetype end,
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
                currentSb.location = QString::fromUtf8(val.constData(), val.size());
                currentSb.category = extractCategory(currentSb.location);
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
    void parseRepo(const QString &repoPath, const QString &repoName, const QString &expectedTag,
                   const QHash<QString, QString> &localPkgVersions,
                   const QSet<QString> &packagesFoundInRepos,
                   QList<SlackBuildInfo> &sbList, bool &outHasCats,
                   const std::atomic<bool> *cancel) {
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
            sbList = parseChunk(content.constData(), 0, totalSize, repoName, expectedTag,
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
                    res.items = parseChunk(rawBuf, b.start, b.end, repoName, expectedTag,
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

    /**
     * @brief Scans KLASS_SLACKBUILDS_DB and loads all configured SlackBuild repositories.
     * @param localPkgVersions Map of locally installed package names to their version strings.
     * @param packagesFoundInRepos Set of package names already matched in binary repositories.
     * @param cancel Optional atomic cancellation flag.
     * @return Map of SlackBuild repository names to their parsed SlackBuildRepoData.
     */
    QMap<QString, SlackBuildRepoData> loadAll(const QHash<QString, QString> &localPkgVersions,
                                              const QSet<QString> &packagesFoundInRepos,
                                              const std::atomic<bool> *cancel) {
        QMap<QString, SlackBuildRepoData> cache;
        if (!QDir(KLASS_SLACKBUILDS_DB).exists())
            return cache;

        QMap<QString, QPair<QString, QString> > sbMirrorMap;
        if (const QString sbUrl = Mirrors::activeSlackBuild(); !sbUrl.isEmpty())
            sbMirrorMap.insert(SLACKBUILD_OFFICIAL, {sbUrl, SLACKBUILD_OFFICIAL_TAG});

        for (const auto &entry: Mirrors::listActiveSlackBuilds())
            sbMirrorMap.insert(entry.name, {entry.url, entry.tag});

        QDirIterator itSb(KLASS_SLACKBUILDS_DB, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::NoIteratorFlags);

        while (itSb.hasNext()) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return {};

            itSb.next();
            const QString repoName = itSb.fileName();
            if (!sbMirrorMap.contains(repoName))
                continue;

            const auto &[sbUrl, sbTag] = sbMirrorMap.value(repoName);
            const QString repoPath = itSb.filePath() + u'/';
            QList<SlackBuildInfo> sbList;
            bool hasCats{false};
            parseRepo(repoPath, repoName, sbTag, localPkgVersions, packagesFoundInRepos,
                      sbList, hasCats, cancel);

            if (cancel && cancel->load(std::memory_order_relaxed))
                return {};

            if (sbList.isEmpty())
                continue;

            cache.insert(repoName, {hasCats, sbUrl, sbTag, std::move(sbList)});
        }

        return cache;
    }

    /**
     * @brief Looks up metadata for a specific SlackBuild in @p cache.
     * @param cache Loaded SlackBuild repository cache.
     * @param repo Name of the SlackBuild repository.
     * @param name SlackBuild name.
     * @param version SlackBuild repository version or installed full version string.
     * @return Matching SlackBuildInfo entry, or an empty struct if not found.
     */
    SlackBuildInfo findInfo(const QMap<QString, SlackBuildRepoData> &cache,
                            const QString &repo, const QString &name, const QString &version) {
        if (!repo.isEmpty()) {
            if (const auto it = cache.constFind(repo); it != cache.constEnd()) {
                for (const auto &sb: it.value().slackBuilds) {
                    if (sb.name == name && (sb.version == version || sb.installedVersion == version))
                        return sb;
                }
            }
        }
        return SlackBuildInfo{};
    }
}
