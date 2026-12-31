/**
 * @file HelperUtils.cpp
 * @brief Implementation of helper utilities for network operations, database updates, and package/SlackBuild transactions.
 */

#include <QDir>
#include <QEventLoop>
#include <QProcess>
#include <QRegularExpression>

#include <AdminConfigManager.hpp>
#include <HelperProtocol.hpp>
#include <HelperUtils.hpp>
#include <Mirrors.hpp>
#include <RepoVerificationManager.hpp>
#include <SlackwareUtils.hpp>

#include <sys/utsname.h>

/**
 * @brief Returns true for environment variable names reserved by Klass or unsafe to override as root.
 * @param key Candidate variable name.
 * @return True if @p key must be ignored from user-provided environment strings.
 */
bool HelperUtils::isProtectedEnvKey(const QString &key) {
    return key == QLatin1String("OUTPUT") ||
           key == QLatin1String("LD_PRELOAD") ||
           key == QLatin1String("LD_LIBRARY_PATH") ||
           key == QLatin1String("LD_AUDIT") ||
           key == QLatin1String("IFS");
}

/**
 * @brief Parses space-separated KEY=VALUE pairs (supporting single/double quotes) into validated entries.
 * @param rawEnv Raw environment string.
 * @return List of validated (key, value) pairs.
 */
QList<QPair<QString, QString> > HelperUtils::parseEnvVars(const QString &rawEnv) {
    static const QRegularExpression validKeyRegex(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    QList<QPair<QString, QString> > result;

    const qsizetype len = rawEnv.size();
    qsizetype i = 0;

    while (i < len) {
        while (i < len && rawEnv.at(i).isSpace())
            ++i;
        if (i >= len)
            break;

        const qsizetype keyStart = i;
        while (i < len && rawEnv.at(i) != u'=' && !rawEnv.at(i).isSpace())
            ++i;

        if (i >= len || rawEnv.at(i) != u'=') {
            while (i < len && !rawEnv.at(i).isSpace())
                ++i;
            continue;
        }

        const QString key = rawEnv.mid(keyStart, i - keyStart);
        ++i;

        QString value;
        if (i < len && (rawEnv.at(i) == u'"' || rawEnv.at(i) == u'\'')) {
            const QChar quote = rawEnv.at(i++);
            while (i < len && rawEnv.at(i) != quote) {
                if (quote == u'"' && rawEnv.at(i) == u'\\' && i + 1 < len)
                    ++i;
                value.append(rawEnv.at(i++));
            }
            if (i < len && rawEnv.at(i) == quote)
                ++i;
        } else {
            while (i < len && !rawEnv.at(i).isSpace())
                value.append(rawEnv.at(i++));
        }

        if (key.isEmpty() || !validKeyRegex.match(key).hasMatch() || isProtectedEnvKey(key))
            continue;

        if (value.contains(u'\n') || value.contains(u'\r') || value.contains(u'\x1E') || value.contains(u'\x1F'))
            continue;

        mergeEnvVar(result, key, value);
    }

    return result;
}

/**
 * @brief Inserts or replaces a (key, value) pair in place so higher-precedence entries override earlier ones.
 * @param envList Target ordered environment list.
 * @param key Variable name.
 * @param value Variable value.
 */
void HelperUtils::mergeEnvVar(QList<QPair<QString, QString> > &envList, const QString &key, const QString &value) {
    for (auto &pair: envList) {
        if (pair.first == key) {
            pair.second = value;
            return;
        }
    }
    envList.append({key, value});
}

/**
 * @brief Executes the update process for binary package repositories and SlackBuild repositories.
 * @param socket A pointer to the QLocalSocket used for bidirectional communication.
 * @param resume True to skip repositories already completed earlier in this session; false to run from scratch.
 */
void HelperUtils::performUpdate(QLocalSocket *socket, const bool resume) {
    if (!resume)
        completedUpdateRepos.clear();

    socket->write(Protocol::OUTPUT +
                  (resume ? QByteArray("Resuming Update DataBase...") : QByteArray("Starting Update DataBase...")) +
                  Protocol::SEP);
    (void) QDir().mkpath(KLASS_DATABASE);
    (void) QDir().mkpath(KLASS_SLACKBUILDS_DB);

    struct UpdateRepoTarget {
        QString name;
        QString url;
        QString dbRoot;
        bool isSlackBuild;
    };

    const QStringList globalFilesToDownload = {"CHECKSUMS.md5.gz.asc", "CHECKSUMS.md5.gz", "ChangeLog.txt"};
    const QStringList packageFilesToDownload = {"GPG-KEY", "PACKAGES.TXT.gz"};
    const QStringList slackbuildFilesToDownload = {"SLACKBUILDS.TXT.gz"};

    QList<UpdateRepoTarget> repos;

    if (const auto [url, country] = Mirrors::activeOne(); !url.isEmpty()) {
        const auto branches = Mirrors::loadOfficialBranches();
        for (const QString &name: SlackUtils::officialRepos(branches.pasture, branches.testing, branches.extra))
            repos.append({name, SlackUtils::branchUrl(url, name), KLASS_DATABASE, false});
    }
    for (const auto &[name, url]: Mirrors::listActive())
        repos.append({name, url, KLASS_DATABASE, false});

    if (const QString sbUrl = Mirrors::activeSlackBuild(); !sbUrl.isEmpty())
        repos.append({SLACKBUILD_OFFICIAL, sbUrl, KLASS_SLACKBUILDS_DB, true});

    for (const auto &[name, url, tag]: Mirrors::listActiveSlackBuilds())
        repos.append({name, url, KLASS_SLACKBUILDS_DB, true});

    AdminConfigManager adminConfig;
    const bool globalVerifySignature = adminConfig.verifySignature();
    const bool globalVerifyChecksum = adminConfig.verifyChecksum();

    bool updateFailed = false;
    QString updateErrorMsg;

    for (const auto &[name, url, dbRoot, isSlackBuild]: repos) {
        socket->waitForReadyRead(0);
        if (operationCancelled) break;

        const QString repoKey = (isSlackBuild ? QStringLiteral("SB:") : QStringLiteral("BIN:")) + name;
        if (resume && completedUpdateRepos.contains(repoKey)) {
            socket->write(Protocol::OUTPUT + QByteArray("\nSkipping already updated ") +
                          (isSlackBuild ? QByteArray("SlackBuild ") : QByteArray("Mirror ")) +
                          name.toUtf8() + Protocol::SEP);
            continue;
        }

        const QString dbDir = dbRoot + name + u'/';
        (void) QDir().mkpath(dbDir);

        const QByteArray label = isSlackBuild ? QByteArray("\nUpdating SlackBuild ") : QByteArray("\nUpdating Mirror ");
        socket->write(Protocol::OUTPUT + label + name.toUtf8() + " : " + url.toUtf8() + Protocol::SEP);

        const QStringList filesToDownload =
                globalFilesToDownload + (isSlackBuild ? slackbuildFilesToDownload : packageFilesToDownload);
        const QString indexPrefix = isSlackBuild ? QStringLiteral("SLACKBUILDS.TXT") : QStringLiteral("PACKAGES.TXT");
        bool indexDownloaded = false;

        for (const QString &fileName: filesToDownload) {
            if (socket->readAll().contains(Protocol::CANCEL_OPERATION))
                operationCancelled = true;

            QStringList targets{};
            if (fileName.startsWith("ChangeLog")) {
                if (!SlackUtils::isOfficialSubBranch(name)) {
                    targets << fileName;
                    targets << "../" + fileName;
                    targets << "../../" + fileName;
                }
            } else if (fileName.endsWith(".gz.asc")) {
                targets << fileName;
                targets << fileName.left(fileName.length() - 6) + "asc";
            } else if (fileName.endsWith(".gz")) {
                targets << fileName;
                targets << fileName.left(fileName.length() - 3);
            } else
                targets << fileName;

            for (const QString &targetFile: targets) {
                const QString targetUrl = url + (url.endsWith('/') ? "" : "/") + targetFile;
                const auto saveName = fileName.startsWith("ChangeLog") ? QStringLiteral("ChangeLog.txt") : targetFile;
                const QString savePath = dbDir + saveName;

                const auto res = Utils::download(QUrl(targetUrl), savePath, {}, [this, socket] {
                    return checkSocketCancellation(socket, operationCancelled);
                });

                if (operationCancelled) {
                    QFile::remove(savePath);
                    break;
                }

                if (res.success) {
                    if (fileName.startsWith(indexPrefix))
                        indexDownloaded = true;

                    socket->write(Protocol::OUTPUT + QByteArray("    --> Download File ") + targetUrl.toUtf8() +
                                  Protocol::SEP);
                    break;
                }

                if (Utils::isNetworkError(res.error)) {
                    updateFailed = true;
                    updateErrorMsg = QStringLiteral("Network error while downloading %1 from %2: %3")
                            .arg(targetFile, name, networkErrorDetail(res));
                    socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + updateErrorMsg.toUtf8() +
                                  QByteArray(". Aborting update.") + Protocol::SEP);
                    break;
                }

                const auto msg = "StatusCode " + QString::number(res.statusCode) + " -> " + QString::number(res.error);
                QTextStream(stdout) << msg;
            }
            if (operationCancelled || updateFailed) break;
        }

        if (operationCancelled || updateFailed) break;

        if (!indexDownloaded) {
            updateFailed = true;
            updateErrorMsg = QStringLiteral("Failed to download %1 from %2").arg(indexPrefix, name);
            socket->write(Protocol::OUTPUT + QByteArray("ERROR: Failed to download ") + indexPrefix.toUtf8() +
                          QByteArray(" for ") + name.toUtf8() + QByteArray(". Aborting update.") + Protocol::SEP);
            break;
        }

        bool checkChecksumSig = false;
        bool checkChecksum = false;
        if (SlackUtils::isOfficialRepo(name)) {
            checkChecksumSig = globalVerifySignature;
            checkChecksum = globalVerifyChecksum;
        } else {
            const auto repoVerif = RepoVerificationManager::getVerification(name);
            checkChecksumSig = globalVerifySignature && repoVerif.verifyChecksumSig;
            checkChecksum = globalVerifyChecksum && repoVerif.verifyChecksum;
        }

        QString checksumFile, checksumAscFile;
        if (QFile::exists(dbDir + "CHECKSUMS.md5.gz"))
            checksumFile = dbDir + "CHECKSUMS.md5.gz";
        else if (QFile::exists(dbDir + "CHECKSUMS.md5"))
            checksumFile = dbDir + "CHECKSUMS.md5";

        if (QFile::exists(dbDir + "CHECKSUMS.md5.gz.asc"))
            checksumAscFile = dbDir + "CHECKSUMS.md5.gz.asc";
        else if (QFile::exists(dbDir + "CHECKSUMS.md5.asc"))
            checksumAscFile = dbDir + "CHECKSUMS.md5.asc";

        if (checkChecksumSig) {
            if (checksumFile.isEmpty()) {
                updateFailed = true;
                updateErrorMsg = QStringLiteral("Missing CHECKSUMS file for ") + name;
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: Missing CHECKSUMS file for ") + name.toUtf8() +
                              ". Purging directory and aborting update." + Protocol::SEP + Protocol::VERIFY_ALERT +
                              QByteArray("MISSING_CHECKSUM_FILE|") + name.toUtf8() + QByteArray("|CHECKSUMS.md5") +
                              Protocol::SEP);
                QDir(dbDir).removeRecursively();
                break;
            }

            if (checksumAscFile.isEmpty()) {
                updateFailed = true;
                updateErrorMsg = QStringLiteral("Missing CHECKSUMS signature (.asc) file for ") + name;
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: Missing CHECKSUMS signature (.asc) file for ") +
                              name.toUtf8() + ". Purging directory and aborting update." + Protocol::SEP +
                              Protocol::VERIFY_ALERT + QByteArray("CHECKSUM_SIG_ERROR|") + name.toUtf8() +
                              QByteArray("|CHECKSUMS.md5.asc") + Protocol::SEP);
                QDir(dbDir).removeRecursively();
                break;
            }

            socket->write(
                Protocol::OUTPUT + QByteArray("    --> Verifying CHECKSUMS GPG signature...") + Protocol::SEP);
            if (!verifyGpgSignature(checksumAscFile, checksumFile, name)) {
                updateFailed = true;
                updateErrorMsg = QStringLiteral("CHECKSUMS signature verification failed for ") + name;
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: CHECKSUMS signature verification FAILED for ") +
                              name.toUtf8() + ". Purging corrupted directory and aborting update." + Protocol::SEP +
                              Protocol::VERIFY_ALERT + QByteArray("CHECKSUM_SIG_ERROR|") + name.toUtf8() +
                              QByteArray("|CHECKSUMS.md5") + Protocol::SEP);
                QDir(dbDir).removeRecursively();
                break;
            }
            socket->write(Protocol::OUTPUT + QByteArray("    --> CHECKSUMS signature valid and verified.") +
                          Protocol::SEP);
        } else if (checkChecksum && checksumFile.isEmpty()) {
            updateFailed = true;
            updateErrorMsg = QStringLiteral("Missing CHECKSUMS file for ") + name;
            socket->write(Protocol::OUTPUT + QByteArray("ERROR: Missing CHECKSUMS file for ") + name.toUtf8() +
                          ". Purging directory and aborting update." + Protocol::SEP + Protocol::VERIFY_ALERT +
                          QByteArray("MISSING_CHECKSUM_FILE|") + name.toUtf8() + QByteArray("|CHECKSUMS.md5") +
                          Protocol::SEP);
            QDir(dbDir).removeRecursively();
            break;
        }

        completedUpdateRepos.insert(repoKey);
    }

    if (updateFailed) {
        socket->write(Protocol::LOG + QByteArray("Update Failed: ") + updateErrorMsg.toUtf8() + Protocol::SEP +
                      Protocol::UPDATE_FAILED + updateErrorMsg.toUtf8() + Protocol::SEP);
    } else if (operationCancelled) {
        completedUpdateRepos.clear();
        socket->write(Protocol::OUTPUT + QByteArray("\nUpdate cancelled by user.") + Protocol::SEP + Protocol::LOG +
                      QByteArray("Cancelled Update.") + Protocol::SEP + Protocol::UPDATE_CANCELLED + Protocol::SEP);
    } else {
        completedUpdateRepos.clear();
        socket->write(Protocol::OUTPUT + QByteArray("\nUpdated DataBase Successful!") + Protocol::SEP +
                      Protocol::UPDATE_DONE + Protocol::SEP);
    }
}

/**
 * @brief Downloads SLACKBUILD FILES and source archives into /var/lib/klass/slackbuilds/<name>/,
 *        compiles via ./<name>.SlackBuild, and installs the generated package.
 * @param socket Communication socket to GUI.
 * @param task TaskManager instance for PTY command execution.
 * @param pkg SlackBuild transaction descriptor.
 * @param globalVerifyChecksum Global checksum verification flag from klass.conf.
 * @param keepCache Whether generated .txz packages should remain cached in KLASS_PACKAGES.
 * @param globalSbEnv Effective global SlackBuild environment variables for this transaction.
 * @param outErrorMsg Output error reason if build or verification fails.
 * @return True if downloaded, build, and install succeeded; false otherwise.
 */
bool HelperUtils::processSlackBuildPkg(QLocalSocket *socket, TaskManager *task, const TransactionPkg &pkg,
                                       const bool globalVerifyChecksum, const bool keepCache,
                                       const QString &globalSbEnv, QString &outErrorMsg) {
    const bool isUpdateBuild = (pkg.action == QLatin1String("UPDATE_BUILD"));
    const QString buildDir = KLASS_SLACKBUILDS + pkg.name + u'/';

    socket->write(Protocol::OUTPUT + QByteArray("\nPreparing SlackBuild ") + pkg.name.toUtf8() +
                  QByteArray(" (") + pkg.version.toUtf8() + QByteArray(")...") + Protocol::SEP);

    if (isUpdateBuild && QDir(buildDir).exists())
        QDir(buildDir).removeRecursively();

    (void) QDir().mkpath(buildDir);

    QString baseUrl = pkg.sbBaseUrl;
    if (!baseUrl.isEmpty() && !baseUrl.endsWith(u'/'))
        baseUrl += u'/';

    QString cleanLoc = pkg.sbLocation;
    if (cleanLoc.startsWith(QLatin1String("./")))
        cleanLoc = cleanLoc.mid(2);
    while (cleanLoc.startsWith(u'/'))
        cleanLoc = cleanLoc.mid(1);
    if (!cleanLoc.isEmpty() && !cleanLoc.endsWith(u'/'))
        cleanLoc += u'/';

    const QString sbFolderUrl = baseUrl + cleanLoc;
    const QStringList sbFiles = pkg.sbFiles.split(u' ', Qt::SkipEmptyParts);
    if (sbFiles.isEmpty()) {
        outErrorMsg = QStringLiteral("Missing SLACKBUILD FILES for ") + pkg.name;
        socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
        return false;
    }

    for (const QString &fileName: sbFiles) {
        if (checkSocketCancellation(socket, operationCancelled))
            return false;

        const QString fileUrl = sbFolderUrl + fileName;
        const QString filePath = buildDir + fileName;

        if (!QFile::exists(filePath)) {
            socket->write(Protocol::OUTPUT + QByteArray("    --> Downloading ") + fileName.toUtf8() + Protocol::SEP);
            const auto res = Utils::download(QUrl(fileUrl), filePath, {}, [this, socket] {
                return checkSocketCancellation(socket, operationCancelled);
            });

            if (operationCancelled)
                return false;

            if (!res.success) {
                if (Utils::isNetworkError(res.error)) {
                    outErrorMsg = QStringLiteral("Network error while downloading %1 for %2: %3")
                            .arg(fileName, pkg.name, networkErrorDetail(res));
                } else {
                    outErrorMsg = QStringLiteral("Failed to download SlackBuild file %1 for %2").
                            arg(fileName, pkg.name);
                }
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
                return false;
            }
        }

        if (fileName == pkg.name + QLatin1String(".SlackBuild")) {
            QFile::setPermissions(filePath,
                                  QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
                                  QFileDevice::ReadGroup | QFileDevice::ExeGroup |
                                  QFileDevice::ReadOther | QFileDevice::ExeOther);
        }
    }

    const auto verif = RepoVerificationManager::getVerification(pkg.repoName);
    const bool checkChecksum = globalVerifyChecksum && verif.verifyChecksum;

    const QStringList srcUrls = pkg.fullDownloadUrl.split(u' ', Qt::SkipEmptyParts);
    const QStringList srcMd5s = pkg.md5sum.split(u' ', Qt::SkipEmptyParts);

    for (int i = 0; i < srcUrls.size(); ++i) {
        if (checkSocketCancellation(socket, operationCancelled))
            return false;

        const QString &srcUrl = srcUrls.at(i);
        QString srcFileName = QUrl(srcUrl).fileName();
        if (srcFileName.isEmpty())
            srcFileName = srcUrl.mid(srcUrl.lastIndexOf(u'/') + 1);

        const QString srcPath = buildDir + srcFileName;
        const QString expectedMd5 = (i < srcMd5s.size()) ? srcMd5s.at(i).trimmed() : QString{};

        if (checkChecksum && expectedMd5.isEmpty()) {
            outErrorMsg = QStringLiteral("Missing checksum for source %1").arg(srcFileName);
            socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP +
                          Protocol::VERIFY_ALERT + QByteArray("MISSING_PKG_CHECKSUM|") + pkg.repoName.toUtf8() + "|" +
                          srcFileName.toUtf8() + Protocol::SEP);
            return false;
        }

        bool needDownload = true;
        if (QFile::exists(srcPath)) {
            if (checkChecksum) {
                if (calculateLocalMd5(srcPath) == expectedMd5) {
                    socket->write(Protocol::OUTPUT + QByteArray("    --> Source already downloaded and verified: ") +
                                  srcFileName.toUtf8() + Protocol::SEP);
                    needDownload = false;
                } else {
                    socket->write(
                        Protocol::OUTPUT + QByteArray("    --> Local source checksum mismatch. Re-downloading: ") +
                        srcFileName.toUtf8() + Protocol::SEP);
                }
            } else {
                socket->write(Protocol::OUTPUT + QByteArray("    --> Source already exists locally: ") +
                              srcFileName.toUtf8() + Protocol::SEP);
                needDownload = false;
            }
        }

        if (needDownload) {
            socket->write(Protocol::OUTPUT + QByteArray("    --> Downloading source: ") + srcUrl.toUtf8() +
                          Protocol::SEP);
            const auto res = Utils::download(QUrl(srcUrl), srcPath, {}, [this, socket] {
                return checkSocketCancellation(socket, operationCancelled);
            });

            if (operationCancelled)
                return false;

            if (!res.success) {
                if (Utils::isNetworkError(res.error)) {
                    outErrorMsg = QStringLiteral("Network error while downloading source %1 for %2: %3")
                            .arg(srcFileName, pkg.name, networkErrorDetail(res));
                } else {
                    outErrorMsg = QStringLiteral("Failed to download source %1 for %2").arg(srcFileName, pkg.name);
                }
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
                return false;
            }

            if (checkChecksum && res.computedMd5 != expectedMd5) {
                QFile::remove(srcPath);
                outErrorMsg = QStringLiteral("Checksum mismatch for source %1").arg(srcFileName);
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
                return false;
            }

            if (checkChecksum) {
                socket->write(Protocol::OUTPUT + QByteArray("    --> Source checksum successfully validated.") +
                              Protocol::SEP);
            }
        }
    }

    const QString pkgTargetDir = KLASS_PACKAGES + pkg.repoName + u'/' + pkg.category + u'/';
    const QString outputDir = pkgTargetDir + pkg.name + QStringLiteral("_sbout");
    QDir(outputDir).removeRecursively();
    (void) QDir().mkpath(outputDir);

    auto runBuildTask = [&](const QString &cmd, const QStringList &args,
                            const QString &workingDir, const QStringList &envVars) -> int {
        int code = -1;
        QEventLoop loop;
        const auto conn = connect(task, &TaskManager::commandFinished, &loop, [&](const int exitCode) {
            code = exitCode;
            loop.quit();
        });
        task->startCommand(cmd, args, workingDir, envVars);
        loop.exec();
        disconnect(conn);
        return code;
    };

    QList<QPair<QString, QString> > mergedEnv = parseEnvVars(globalSbEnv);
    if (!pkg.sbTag.isEmpty())
        mergeEnvVar(mergedEnv, QStringLiteral("TAG"), pkg.sbTag);

    for (const auto &[key, val]: parseEnvVars(pkg.sbEnv))
        mergeEnvVar(mergedEnv, key, val);

    mergeEnvVar(mergedEnv, QStringLiteral("OUTPUT"), outputDir);

    QStringList buildEnv;
    buildEnv.reserve(mergedEnv.size());
    for (const auto &[key, val]: std::as_const(mergedEnv))
        buildEnv << (key + u'=' + val);

    socket->write(Protocol::OUTPUT + QByteArray("\nCompiling ") + pkg.name.toUtf8() +
                  QByteArray(".SlackBuild...") + Protocol::SEP);
    const int buildExit = runBuildTask(QStringLiteral("./%1.SlackBuild").arg(pkg.name), {}, buildDir, buildEnv);

    if (operationCancelled) {
        QDir(outputDir).removeRecursively();
        return false;
    }

    if (buildExit != 0) {
        QDir(outputDir).removeRecursively();
        outErrorMsg = QStringLiteral("Compilation failed for %1 (exit code %2)").arg(pkg.name).arg(buildExit);
        socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
        return false;
    }

    QString builtPkgPath;
    const QStringList archiveFilters = {
        QStringLiteral("*.txz"), QStringLiteral("*.tgz"), QStringLiteral("*.tlz"), QStringLiteral("*.tbz")
    };

    if (const QStringList outFiles = QDir(outputDir).entryList(archiveFilters, QDir::Files, QDir::Time);
        !outFiles.isEmpty()) {
        const QString &builtName = outFiles.first();
        const QString finalPath = pkgTargetDir + builtName;
        QFile::remove(finalPath);
        if (QFile::rename(outputDir + u'/' + builtName, finalPath))
            builtPkgPath = finalPath;
        else
            builtPkgPath = outputDir + u'/' + builtName;
    } else {
        const QStringList tmpFilters = {
            QStringLiteral("%1-%2-*.txz").arg(pkg.name, pkg.version),
            QStringLiteral("%1-%2-*.tgz").arg(pkg.name, pkg.version),
            QStringLiteral("%1-%2-*.tlz").arg(pkg.name, pkg.version),
            QStringLiteral("%1-%2-*.tbz").arg(pkg.name, pkg.version)
        };
        if (const QStringList tmpFiles = QDir(QStringLiteral("/tmp")).entryList(tmpFilters, QDir::Files, QDir::Time);
            !tmpFiles.isEmpty()) {
            const QString &builtName = tmpFiles.first();
            const QString finalPath = pkgTargetDir + builtName;
            QFile::remove(finalPath);
            if (QFile::rename(QStringLiteral("/tmp/") + builtName, finalPath))
                builtPkgPath = finalPath;
            else
                builtPkgPath = QStringLiteral("/tmp/") + builtName;
        }
    }

    if (builtPkgPath.isEmpty() || !QFile::exists(builtPkgPath)) {
        QDir(outputDir).removeRecursively();
        outErrorMsg = QStringLiteral("Built package archive not found for ") + pkg.name;
        socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
        return false;
    }

    QStringList installArgs;
    if (pkg.action == QLatin1String("REBUILD"))
        installArgs << QStringLiteral("--install-new") << QStringLiteral("--reinstall") << builtPkgPath;
    else
        installArgs << QStringLiteral("--install-new") << builtPkgPath;

    const int installExit = runBuildTask(QStringLiteral("/sbin/upgradepkg"), installArgs, {}, {});
    QDir(outputDir).removeRecursively();

    if (!keepCache && builtPkgPath.startsWith(KLASS_PACKAGES))
        QFile::remove(builtPkgPath);

    if (operationCancelled)
        return false;

    if (installExit != 0) {
        outErrorMsg = QStringLiteral("Failed to install built package %1 (exit code %2)").arg(pkg.name).
                arg(installExit);
        socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + outErrorMsg.toUtf8() + Protocol::SEP);
        return false;
    }

    return true;
}

/**
 * @brief Processes the download, validation, compilation, and installation for a transaction.
 * @param socket Communication socket to GUI.
 * @param task TaskManager instance for dispatching final installation commands.
 * @param pkgs List of packages and SlackBuilds to be processed.
 * @param hasGlobalSbEnv True when the transaction payload explicitly carried a GLOBAL_SB_ENV override.
 * @param globalSbEnvOverride Temporary global SlackBuild environment string sent by the GUI.
 */
void HelperUtils::processTransaction(QLocalSocket *socket, TaskManager *task, const QList<TransactionPkg> &pkgs,
                                     const bool hasGlobalSbEnv, const QString &globalSbEnvOverride) {
    socket->write(Protocol::OUTPUT + QByteArray("Starting transaction processing...") + Protocol::SEP);
    QStringList installList, reinstallList, removeList;
    QList<TransactionPkg> slackBuildList;
    bool kernelOperated = false;
    bool txFailed = false;
    QString txErrorMsg;

    AdminConfigManager adminConfig;
    const bool globalVerifyChecksum = adminConfig.verifyChecksum();
    const bool globalVerifySignature = adminConfig.verifySignature();
    const bool keepCache = adminConfig.keepCache();

    for (const auto &pkg: pkgs) {
        if (socket->readAll().contains(Protocol::CANCEL_OPERATION)) {
            operationCancelled = true;
            break;
        }

        if (pkg.name.startsWith(QLatin1String("kernel-"), Qt::CaseInsensitive))
            kernelOperated = true;

        if (pkg.action == QLatin1String("BUILD") ||
            pkg.action == QLatin1String("UPDATE_BUILD") ||
            pkg.action == QLatin1String("REBUILD")) {
            slackBuildList.append(pkg);
            continue;
        }

        if (pkg.action == QLatin1String("REMOVE")) {
            removeList.append(pkg.name);
            continue;
        }

        if (pkg.fullDownloadUrl.startsWith(u'/')) {
            if (!QFile::exists(pkg.fullDownloadUrl)) {
                txFailed = true;
                txErrorMsg = QStringLiteral("Local package not found: ") + pkg.fullDownloadUrl;
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: Local package not found: ") +
                              pkg.fullDownloadUrl.toUtf8() + Protocol::SEP);
                break;
            }
            if (pkg.action == QLatin1String("REINSTALL"))
                reinstallList.append(pkg.fullDownloadUrl);
            else
                installList.append(pkg.fullDownloadUrl);
            continue;
        }

        if (pkg.fullDownloadUrl.isEmpty()) continue;

        const QString fileName = pkg.fullDownloadUrl.mid(pkg.fullDownloadUrl.lastIndexOf(u'/') + 1);
        socket->write(Protocol::OUTPUT + QByteArray("\nProcessing ") + fileName.toUtf8() + "..." + Protocol::SEP);

        bool checkChecksum = false, checkSignature = false;

        if (SlackUtils::isOfficialRepo(pkg.repoName)) {
            checkChecksum = globalVerifyChecksum;
            checkSignature = globalVerifySignature;
        } else {
            const auto verif = RepoVerificationManager::getVerification(pkg.repoName);
            checkChecksum = globalVerifyChecksum && verif.verifyChecksum;
            checkSignature = globalVerifySignature && verif.verifySig;
        }

        if (checkChecksum && pkg.md5sum.trimmed().isEmpty()) {
            txFailed = true;
            txErrorMsg = QStringLiteral("Missing checksum for ") + fileName;
            socket->write(Protocol::OUTPUT + QByteArray("ERROR: Missing checksum for ") + fileName.toUtf8() +
                          ". Aborting." + Protocol::SEP + Protocol::VERIFY_ALERT + QByteArray("MISSING_PKG_CHECKSUM|") +
                          pkg.repoName.toUtf8() + "|" + fileName.toUtf8() + Protocol::SEP);
            break;
        }

        if (checkSignature && pkg.ascUrl.trimmed().isEmpty()) {
            txFailed = true;
            txErrorMsg = QStringLiteral("Missing signature (.asc) for ") + fileName;
            socket->write(Protocol::OUTPUT + QByteArray("ERROR: Missing signature (.asc) for ") + fileName.toUtf8() +
                          ". Aborting." + Protocol::SEP + Protocol::VERIFY_ALERT + QByteArray("MISSING_PKG_ASC|") +
                          pkg.repoName.toUtf8() + "|" + fileName.toUtf8() + Protocol::SEP);
            break;
        }

        const QString targetDir = KLASS_PACKAGES + pkg.repoName + u'/' + pkg.category + u'/';
        (void) QDir().mkpath(targetDir);
        const QString savePath = targetDir + fileName;

        bool needDownloadPkg = true;
        if (QFile::exists(savePath)) {
            if (checkChecksum) {
                if (calculateLocalMd5(savePath) == pkg.md5sum) {
                    socket->write(
                        Protocol::OUTPUT + QByteArray("    --> Package already downloaded and verified. Skipping.") +
                        Protocol::SEP);
                    needDownloadPkg = false;
                } else {
                    socket->write(
                        Protocol::OUTPUT + QByteArray("    --> Local package checksum mismatch. Re-downloading.") +
                        Protocol::SEP);
                }
            } else {
                socket->write(Protocol::OUTPUT + QByteArray("    --> Package already exists locally.") + Protocol::SEP);
                needDownloadPkg = false;
            }
        }

        if (needDownloadPkg) {
            socket->write(Protocol::OUTPUT + QByteArray("    --> Downloading package from: ") +
                          pkg.fullDownloadUrl.toUtf8() + Protocol::SEP);
            const auto res = Utils::download(QUrl(pkg.fullDownloadUrl), savePath, {}, [this, socket] {
                return checkSocketCancellation(socket, operationCancelled);
            });

            if (operationCancelled) break;

            if (!res.success) {
                txFailed = true;
                if (Utils::isNetworkError(res.error)) {
                    txErrorMsg = QStringLiteral("Network error while downloading %1: %2")
                            .arg(fileName, networkErrorDetail(res));
                    socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + txErrorMsg.toUtf8() +
                                  QByteArray(". Aborting.") + Protocol::SEP);
                } else {
                    txErrorMsg = QStringLiteral("Failed to download ") + fileName;
                    socket->write(Protocol::OUTPUT + QByteArray("ERROR: Failed to download ") + fileName.toUtf8() +
                                  ". Aborting." + Protocol::SEP);
                }
                break;
            }

            if (checkChecksum) {
                if (res.computedMd5 != pkg.md5sum) {
                    txFailed = true;
                    txErrorMsg = QStringLiteral("Checksum mismatch for ") + fileName;
                    socket->write(Protocol::OUTPUT + QByteArray("ERROR: Failed to verify checksum for ") +
                                  fileName.toUtf8() + ". Aborting." + Protocol::SEP);
                    QFile::remove(savePath);
                    break;
                }
                socket->write(
                    Protocol::OUTPUT + QByteArray("    --> Checksum successfully validated.") + Protocol::SEP);
            }
        }

        if (operationCancelled) break;

        if (checkSignature) {
            const QString ascName = pkg.ascUrl.mid(pkg.ascUrl.lastIndexOf(u'/') + 1);
            const QString ascPath = targetDir + ascName;

            bool needDownloadAsc = true;
            if (QFile::exists(ascPath)) {
                if (!pkg.ascMd5sum.isEmpty()) {
                    if (calculateLocalMd5(ascPath) == pkg.ascMd5sum)
                        needDownloadAsc = false;
                } else {
                    needDownloadAsc = false;
                }
            }

            if (needDownloadAsc) {
                socket->write(Protocol::OUTPUT + QByteArray("    --> Downloading signature: ") + ascName.toUtf8() +
                              Protocol::SEP);
                const auto ascRes = Utils::download(QUrl(pkg.ascUrl), ascPath, {}, [this, socket] {
                    return checkSocketCancellation(socket, operationCancelled);
                });

                if (operationCancelled) break; //NOLINT

                if (!ascRes.success) {
                    txFailed = true;
                    if (Utils::isNetworkError(ascRes.error)) {
                        txErrorMsg = QStringLiteral("Network error while downloading signature %1: %2")
                                .arg(ascName, networkErrorDetail(ascRes));
                        socket->write(Protocol::OUTPUT + QByteArray("ERROR: ") + txErrorMsg.toUtf8() +
                                      QByteArray(". Aborting.") + Protocol::SEP);
                    } else {
                        txErrorMsg = QStringLiteral("Failed to download signature (.asc) for ") + fileName;
                        socket->write(Protocol::OUTPUT + QByteArray("ERROR: No download signature for ") +
                                      fileName.toUtf8() + ". Aborting." + Protocol::SEP + Protocol::VERIFY_ALERT +
                                      QByteArray("MISSING_PKG_ASC|") + pkg.repoName.toUtf8() + "|" + fileName.toUtf8() +
                                      Protocol::SEP);
                    }
                    break;
                }

                if (!pkg.ascMd5sum.isEmpty()) {
                    if (ascRes.computedMd5 != pkg.ascMd5sum) {
                        txFailed = true;
                        txErrorMsg = QStringLiteral("MD5 mismatch for signature file ") + ascName;
                        socket->write(Protocol::OUTPUT + QByteArray("ERROR: MD5 mismatch for signature file ") +
                                      ascName.toUtf8() + ". Aborting." + Protocol::SEP);
                        QFile::remove(ascPath);
                        break;
                    }
                }
            }

            socket->write(Protocol::OUTPUT + QByteArray("    --> Verifying GPG signature...") + Protocol::SEP);
            if (!verifyGpgSignature(ascPath, savePath, pkg.repoName)) {
                txFailed = true;
                txErrorMsg = QStringLiteral("GPG signature check failed for ") + fileName;
                socket->write(Protocol::OUTPUT + QByteArray("ERROR: GPG signature check FAILED for ") +
                              fileName.toUtf8() + ". Aborting." + Protocol::SEP + Protocol::VERIFY_ALERT +
                              QByteArray("PKG_SIG_ERROR|") + pkg.repoName.toUtf8() + "|" + fileName.toUtf8() +
                              Protocol::SEP);
                break;
            }
            socket->write(Protocol::OUTPUT + QByteArray("    --> GPG signature valid and verified.") + Protocol::SEP);
        }

        if (operationCancelled) break; //NOLINT

        if (pkg.action == QLatin1String("INSTALL") || pkg.action == QLatin1String("UPDATE") ||
            pkg.action == QLatin1String("ROLLBACK")) {
            installList.append(savePath);
        } else if (pkg.action == QLatin1String("REINSTALL")) {
            reinstallList.append(savePath);
        }
    }

    if (txFailed) {
        socket->write(Protocol::LOG + QByteArray("Transaction Failed: ") + txErrorMsg.toUtf8() + Protocol::SEP +
                      Protocol::TRANSACTION_FAILED + txErrorMsg.toUtf8() + Protocol::SEP);
        return;
    }

    if (operationCancelled) {
        socket->write(Protocol::OUTPUT + QByteArray("Transaction cancelled by user.") + Protocol::SEP +
                      Protocol::LOG + QByteArray("Transaction Cancelled.") + Protocol::SEP +
                      Protocol::TRANSACTION_CANCELLED + Protocol::SEP);
        return;
    }

    socket->write(
        Protocol::OUTPUT + QByteArray("\n==================================================") + Protocol::SEP);
    socket->write(Protocol::OUTPUT + QByteArray("Executing Package Operations ...") + Protocol::SEP);
    socket->write(
        Protocol::OUTPUT + QByteArray("==================================================\n") + Protocol::SEP);

    auto runTask = [&](const QString &cmd, const QStringList &args) -> int {
        int code = -1;
        QEventLoop loop;
        const auto conn = connect(task, &TaskManager::commandFinished, &loop, [&](const int exitCode) {
            code = exitCode;
            loop.quit();
        });

        task->startCommand(cmd, args);
        loop.exec();
        disconnect(conn);
        return code;
    };

    if (!removeList.isEmpty()) {
        runTask("/sbin/removepkg", removeList);
    }

    if (!installList.isEmpty()) {
        QStringList args;
        args << "--install-new" << installList;
        runTask("/sbin/upgradepkg", args);
    }

    if (!reinstallList.isEmpty()) {
        QStringList args;
        args << "--install-new" << "--reinstall" << reinstallList;
        runTask("/sbin/upgradepkg", args);
    }

    if (!installList.isEmpty() || !reinstallList.isEmpty()) {
        if (!keepCache) {
            socket->write(Protocol::OUTPUT + QByteArray("\nCleaning downloaded packages cache...") + Protocol::SEP);
            if (QDir cacheDir(KLASS_PACKAGES); cacheDir.exists()) {
                cacheDir.removeRecursively();
                (void) QDir().mkpath(KLASS_PACKAGES);
            }
            socket->write(Protocol::OUTPUT + QByteArray("    --> Package cache cleaned.\n") + Protocol::SEP);
        }
    }

    const QString effectiveGlobalSbEnv = hasGlobalSbEnv ? globalSbEnvOverride : adminConfig.slackBuildGlobalEnv();
    bool slackBuildModified = false;
    for (const auto &sbPkg: slackBuildList) {
        if (operationCancelled)
            break;

        if (!processSlackBuildPkg(socket, task, sbPkg, globalVerifyChecksum, keepCache,
                                  effectiveGlobalSbEnv, txErrorMsg)) {
            if (!operationCancelled)
                txFailed = true;
            break;
        }
        slackBuildModified = true;
    }

    if (txFailed) {
        socket->write(Protocol::LOG + QByteArray("Transaction Failed: ") + txErrorMsg.toUtf8() + Protocol::SEP +
                      Protocol::TRANSACTION_FAILED + txErrorMsg.toUtf8() + Protocol::SEP);
        return;
    }

    if (!installList.isEmpty() || !reinstallList.isEmpty() || !removeList.isEmpty() || slackBuildModified) {
        socket->write(Protocol::OUTPUT + QByteArray("\n==================================================") +
                      Protocol::SEP);
        socket->write(Protocol::OUTPUT + QByteArray("Running System Post-Configuration ...") + Protocol::SEP);
        socket->write(Protocol::OUTPUT + QByteArray("==================================================\n") +
                      Protocol::SEP);

        if (adminConfig.postInstallTask(PostInstallTask::UpdateMimeDatabase) &&
            QFile::exists("/usr/bin/update-mime-database") && QDir("/usr/share/mime").exists()) {
            socket->write(Protocol::OUTPUT + QByteArray("\nUpdating MIME database...") + Protocol::SEP);
            runTask("/usr/bin/update-mime-database", {"/usr/share/mime"});
        }

        if (adminConfig.postInstallTask(PostInstallTask::UpdateManDb) && QFile::exists("/usr/bin/mandb")) {
            socket->write(Protocol::OUTPUT + QByteArray("\nUpdating man page database (mandb)...") + Protocol::SEP);
            runTask("/usr/bin/mandb", {"-q"});
        }

        if (adminConfig.postInstallTask(PostInstallTask::UpdateDesktopDatabase) &&
            QFile::exists("/usr/bin/update-desktop-database")) {
            socket->write(Protocol::OUTPUT + QByteArray("\nUpdating desktop database...") + Protocol::SEP);
            runTask("/usr/bin/update-desktop-database", {"-q"});
        }

        if (adminConfig.postInstallTask(PostInstallTask::UpdateGtkIconCache) &&
            QFile::exists("/usr/bin/gtk-update-icon-cache") &&
            QDir("/usr/share/icons/hicolor").exists()) {
            socket->write(Protocol::OUTPUT + QByteArray("\nUpdating icon cache...") + Protocol::SEP);
            runTask("/usr/bin/gtk-update-icon-cache", {"-q", "-t", "-f", "/usr/share/icons/hicolor"});
        }

        if (kernelOperated) {
            if (adminConfig.postInstallTask(PostInstallTask::GenerateInitrd) &&
                QFile::exists("/usr/share/mkinitrd/mkinitrd_command_generator.sh")) {
                socket->write(Protocol::OUTPUT + QByteArray("\nGenerating initrd for generic kernel...") +
                              Protocol::SEP);

                const auto initrdPath = QStringLiteral("/boot/initrd.gz");
                const auto backupPath = QStringLiteral("/boot/initrd.gz.bak");

                if (QFile::exists(initrdPath)) {
                    QFile::remove(backupPath);
                    QFile::copy(initrdPath, backupPath);
                }

                runTask("/bin/sh", {"-c", "/usr/share/mkinitrd/mkinitrd_command_generator.sh | bash"});

                if (QFile::exists(initrdPath)) {
                    utsname u{};
                    uname(&u);
                    const QString kver = QString::fromLatin1(u.release);
                    const QString versionedName = QStringLiteral("initrd-%1.gz").arg(kver);
                    const QString versionedPath = QStringLiteral("/boot/") + versionedName;

                    QFile::remove(versionedPath);
                    if (QFile::rename(initrdPath, versionedPath)) {
                        QFile::remove(initrdPath);
                        QFile::link(versionedName, initrdPath);
                        QFile::remove(backupPath);
                        socket->write(Protocol::OUTPUT + QByteArray("    --> Created /boot/") + versionedName.toUtf8() +
                                      " and updated /boot/initrd.gz\n" + Protocol::SEP);
                    }
                } else if (QFile::exists(backupPath)) {
                    QFile::rename(backupPath, initrdPath);
                    socket->write(Protocol::OUTPUT + QByteArray("Failed to generate new initrd. Restored backup.\n") +
                                  Protocol::SEP);
                }
            }

            if (adminConfig.postInstallTask(PostInstallTask::UpdateGrub) &&
                QFile::exists("/usr/sbin/grub-mkconfig")) {
                socket->write(Protocol::OUTPUT + QByteArray("\nUpdating GRUB bootloader configuration...") +
                              Protocol::SEP);
                runTask("/usr/sbin/grub-mkconfig", {"-o", "/boot/grub/grub.cfg"});
            }

            if (adminConfig.postInstallTask(PostInstallTask::UpdateLilo) &&
                QFile::exists("/sbin/lilo") && QFile::exists("/etc/lilo.conf")) {
                socket->write(Protocol::OUTPUT + QByteArray("\nScanning kernels and updating LILO bootloader...") +
                              Protocol::SEP);

                const auto liloConfPath = QStringLiteral("/etc/lilo.conf");
                const auto backupPath = QStringLiteral("/etc/lilo.conf.klass.bak");

                QFile::remove(backupPath);
                QFile::copy(liloConfPath, backupPath);

                QString liloContent;
                if (QFile f(liloConfPath); f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    liloContent = QString::fromUtf8(f.readAll());
                    f.close();
                }

                QString rootDev;
                static const QRegularExpression rootRegex(R"(^[ \t]*root[ \t]*=[ \t]*([^\s\r\n]+))",
                                                          QRegularExpression::MultilineOption);
                if (const auto match = rootRegex.match(liloContent); match.hasMatch())
                    rootDev = match.captured(1).trimmed();

                utsname u{};
                uname(&u);
                const QString kver = QString::fromLatin1(u.release);
                const QString versionedInitrd = QStringLiteral("/boot/initrd-%1.gz").arg(kver);
                if (!QFile::exists("/boot/initrd.gz") && QFile::exists(versionedInitrd))
                    QFile::link(QStringLiteral("initrd-%1.gz").arg(kver), QStringLiteral("/boot/initrd.gz"));

                const QDir bootDir(QStringLiteral("/boot"));
                const QStringList kernelFiles = bootDir.entryList({QStringLiteral("vmlinuz-*")}, QDir::Files,
                                                                  QDir::Name);

                QString newEntries;
                for (const QString &kName: kernelFiles) {
                    if (kName.endsWith(QLatin1String(".bak")) || kName.endsWith(QLatin1String(".old")) ||
                        kName.endsWith(QLatin1String(".tmp")))
                        continue;

                    const QString fullKernelPath = QStringLiteral("/boot/") + kName;

                    if (liloContent.contains(fullKernelPath))
                        continue;

                    QString ver, label;
                    if (kName.startsWith(QLatin1String("vmlinuz-generic-"))) {
                        ver = kName.mid(16);
                        label = QStringLiteral("gen-") + ver;
                    } else if (kName.startsWith(QLatin1String("vmlinuz-huge-"))) {
                        ver = kName.mid(13);
                        label = QStringLiteral("hug-") + ver;
                    } else if (kName.startsWith(QLatin1String("vmlinuz-"))) {
                        ver = kName.mid(8);
                        label = QStringLiteral("k-") + ver;
                    } else {
                        continue;
                    }

                    if (label.length() > 15)
                        label = label.left(15);

                    const QRegularExpression labelRegex(
                        QStringLiteral(R"(^[ \t]*label[ \t]*=[ \t]*"?%1"?)").arg(QRegularExpression::escape(label)),
                        QRegularExpression::MultilineOption);
                    if (liloContent.contains(labelRegex) || newEntries.contains(labelRegex)) {
                        label = QStringLiteral("k") + label.left(13);
                    }

                    QString initrdPath;
                    if (QFile::exists(QStringLiteral("/boot/initrd-%1.gz").arg(ver))) {
                        initrdPath = QStringLiteral("/boot/initrd-%1.gz").arg(ver);
                    } else if (kName.contains(QLatin1String("generic")) && QFile::exists("/boot/initrd.gz")) {
                        initrdPath = QStringLiteral("/boot/initrd.gz");
                    }

                    newEntries += QStringLiteral("\n# Added by Klass Package Manager\n");
                    newEntries += QStringLiteral("image = %1\n").arg(fullKernelPath);
                    if (!rootDev.isEmpty())
                        newEntries += QStringLiteral("  root = %1\n").arg(rootDev);
                    newEntries += QStringLiteral("  label = %1\n").arg(label);
                    if (!initrdPath.isEmpty())
                        newEntries += QStringLiteral("  initrd = %1\n").arg(initrdPath);
                    newEntries += QStringLiteral("  read-only\n");
                }

                if (!newEntries.isEmpty()) {
                    if (QFile f(liloConfPath); f.open(QIODevice::Append | QIODevice::Text)) {
                        QTextStream out(&f);
                        out << newEntries;
                        f.close();
                    }
                }

                if (QProcess::execute(QStringLiteral("/sbin/lilo"), {QStringLiteral("-t")}) != 0) {
                    socket->write(Protocol::OUTPUT +
                                  QByteArray("LILO test failed with new entries. Restoring previous lilo.conf.\n") +
                                  Protocol::SEP);
                    QFile::remove(liloConfPath);
                    QFile::copy(backupPath, liloConfPath);
                }

                runTask(QStringLiteral("/sbin/lilo"), {});
                QFile::remove(backupPath);
            }

            if (adminConfig.postInstallTask(PostInstallTask::UpdateElilo)) {
                if (const auto efiDir = QStringLiteral("/boot/efi/EFI/Slackware"); QDir(efiDir).exists()) {
                    socket->write(Protocol::OUTPUT +
                                  QByteArray("\nUpdating ELILO bootloader (kernels, initrds and config)...") +
                                  Protocol::SEP);

                    utsname u{};
                    uname(&u);
                    const QString kver = QString::fromLatin1(u.release);
                    const QString versionedInitrd = QStringLiteral("/boot/initrd-%1.gz").arg(kver);
                    if (!QFile::exists("/boot/initrd.gz") && QFile::exists(versionedInitrd)) {
                        QFile::link(QStringLiteral("initrd-%1.gz").arg(kver), QStringLiteral("/boot/initrd.gz"));
                    }

                    auto safeCopy = [](const QString &src, const QString &dst) {
                        if (QFile::exists(src)) {
                            QFile::remove(dst);
                            QFile::copy(src, dst);
                        }
                    };

                    safeCopy(QStringLiteral("/boot/vmlinuz"), efiDir + QStringLiteral("/vmlinuz"));
                    safeCopy(QStringLiteral("/boot/initrd.gz"), efiDir + QStringLiteral("/initrd.gz"));

                    const QDir bootDir(QStringLiteral("/boot"));
                    const QStringList kernelFiles = bootDir.entryList({QStringLiteral("vmlinuz-*")}, QDir::Files,
                                                                      QDir::Name);
                    for (const QString &kName: kernelFiles) {
                        if (kName.endsWith(QLatin1String(".bak")) || kName.endsWith(QLatin1String(".old")) ||
                            kName.endsWith(QLatin1String(".tmp")))
                            continue;
                        safeCopy(QStringLiteral("/boot/") + kName, efiDir + u'/' + kName);
                    }

                    const QStringList initrdFiles = bootDir.entryList({QStringLiteral("initrd-*.gz")}, QDir::Files,
                                                                      QDir::Name);
                    for (const QString &iName: initrdFiles) {
                        if (iName.endsWith(QLatin1String(".bak")) || iName.endsWith(QLatin1String(".old")) ||
                            iName.endsWith(QLatin1String(".tmp")))
                            continue;
                        safeCopy(QStringLiteral("/boot/") + iName, efiDir + u'/' + iName);
                    }

                    if (const QString confPath = efiDir + QStringLiteral("/elilo.conf"); QFile::exists(confPath)) {
                        const QString confBackup = confPath + QStringLiteral(".klass.bak");
                        QFile::remove(confBackup);
                        QFile::copy(confPath, confBackup);

                        QString eliloContent;
                        if (QFile f(confPath); f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                            eliloContent = QString::fromUtf8(f.readAll());
                            f.close();
                        }

                        QString appendLine;
                        static const QRegularExpression appendRegex(R"(^[ \t]*append[ \t]*=.*$)",
                                                                    QRegularExpression::MultilineOption);
                        if (const auto match = appendRegex.match(eliloContent); match.hasMatch())
                            appendLine = match.captured(0).trimmed();

                        QString rootLine;
                        static const QRegularExpression rootRegex(R"(^[ \t]*root[ \t]*=.*$)",
                                                                  QRegularExpression::MultilineOption);
                        if (const auto match = rootRegex.match(eliloContent); match.hasMatch())
                            rootLine = match.captured(0).trimmed();

                        QString newEntries;
                        for (const QString &kName: kernelFiles) {
                            if (kName.endsWith(QLatin1String(".bak")) || kName.endsWith(QLatin1String(".old")) ||
                                kName.endsWith(QLatin1String(".tmp")))
                                continue;

                            const QRegularExpression imageRegex(
                                QStringLiteral(R"(^[ \t]*image[ \t]*=[ \t]*"?%1"?)").arg(
                                    QRegularExpression::escape(kName)), QRegularExpression::MultilineOption);
                            if (eliloContent.contains(imageRegex) || newEntries.contains(imageRegex))
                                continue;

                            QString ver, label;
                            if (kName.startsWith(QLatin1String("vmlinuz-generic-"))) {
                                ver = kName.mid(16);
                                label = QStringLiteral("gen-") + ver;
                            } else if (kName.startsWith(QLatin1String("vmlinuz-huge-"))) {
                                ver = kName.mid(13);
                                label = QStringLiteral("hug-") + ver;
                            } else if (kName.startsWith(QLatin1String("vmlinuz-"))) {
                                ver = kName.mid(8);
                                label = QStringLiteral("k-") + ver;
                            } else {
                                continue;
                            }

                            QString initrdEntry;
                            if (QFile::exists(efiDir + QStringLiteral("/initrd-%1.gz").arg(ver))) {
                                initrdEntry = QStringLiteral("    initrd=initrd-%1.gz\n").arg(ver);
                            } else if (kName.contains(QLatin1String("generic")) &&
                                       QFile::exists(efiDir + QStringLiteral("/initrd.gz"))) {
                                initrdEntry = QStringLiteral("    initrd=initrd.gz\n");
                            }

                            newEntries += QStringLiteral("\n# Added by Klass Package Manager\n");
                            newEntries += QStringLiteral("image=%1\n").arg(kName);
                            newEntries += QStringLiteral("    label=%1\n").arg(label);
                            newEntries += QStringLiteral("    read-only\n");
                            if (!rootLine.isEmpty())
                                newEntries += QStringLiteral("    %1\n").arg(rootLine);
                            if (!appendLine.isEmpty())
                                newEntries += QStringLiteral("    %1\n").arg(appendLine);
                            if (!initrdEntry.isEmpty())
                                newEntries += initrdEntry;
                        }

                        if (!newEntries.isEmpty()) {
                            if (QFile f(confPath); f.open(QIODevice::Append | QIODevice::Text)) {
                                QTextStream out(&f);
                                out << newEntries;
                                f.close();
                            }
                        }
                        QFile::remove(confBackup);
                    }

                    socket->write(
                        Protocol::OUTPUT +
                        QByteArray("    --> ELILO EFI files and config successfully synchronized.\n") + Protocol::SEP);
                }
            }

            if (adminConfig.postInstallTask(PostInstallTask::ReinstallVBoxModules)) {
                if (QFile::exists("/sbin/vboxconfig")) {
                    socket->write(
                        Protocol::OUTPUT + QByteArray("\nRebuilding VirtualBox kernel modules (vboxconfig)...") +
                        Protocol::SEP);
                    runTask("/sbin/vboxconfig", {});
                } else if (QFile::exists("/sbin/rcvboxdrv")) {
                    socket->write(
                        Protocol::OUTPUT + QByteArray("\nRebuilding VirtualBox kernel modules (rcvboxdrv)...") +
                        Protocol::SEP);
                    runTask("/sbin/rcvboxdrv", {"setup"});
                } else if (QFile::exists("/etc/rc.d/rc.vboxdrv")) {
                    socket->write(
                        Protocol::OUTPUT + QByteArray("\nRebuilding VirtualBox kernel modules (rc.vboxdrv)...") +
                        Protocol::SEP);
                    runTask("/etc/rc.d/rc.vboxdrv", {"setup"});
                } else if (QFile::exists("/etc/init.d/vboxdrv")) {
                    socket->write(Protocol::OUTPUT + QByteArray("\nRebuilding VirtualBox kernel modules (vboxdrv)...") +
                                  Protocol::SEP);
                    runTask("/etc/init.d/vboxdrv", {"setup"});
                }
            }
        }
    }

    // NOLINTBEGIN
    if (operationCancelled) {
        socket->write(Protocol::OUTPUT + QByteArray("Operations were interrupted.") + Protocol::SEP);
        socket->write(Protocol::LOG + QByteArray("Transaction Interrupted.") + Protocol::SEP +
                      Protocol::TRANSACTION_CANCELLED + Protocol::SEP);
        return;
    }
    // NOLINTEND

    socket->write(Protocol::OUTPUT + QByteArray("\nAll operations completed successfully!") + Protocol::SEP);
    socket->write(Protocol::LOG + QByteArray("Transaction Finished.") + Protocol::SEP +
                  Protocol::TRANSACTION_DONE + Protocol::SEP);
}

/**
 * @brief Executes a detached OpenPGP signature verification using an active GPGME context.
 * @param ctx Valid GPGME context.
 * @param ascPath Absolute path to the .asc detached signature file.
 * @param pkgPath Absolute path to the target package archive.
 * @return True if the signature is valid, false otherwise.
 */
bool HelperUtils::executeGpgVerification(const gpgme_ctx_t *ctx, const QString &ascPath, const QString &pkgPath) {
    gpgme_data_t sigData = nullptr, textData = nullptr;

    if (gpgme_data_new_from_file(&sigData, ascPath.toLocal8Bit().constData(), 1) != GPG_ERR_NO_ERROR)
        return false;

    if (gpgme_data_new_from_file(&textData, pkgPath.toLocal8Bit().constData(), 1) != GPG_ERR_NO_ERROR) {
        gpgme_data_release(sigData);
        return false;
    }

    const gpgme_error_t err = gpgme_op_verify(*ctx, sigData, textData, nullptr);

    bool isValid = false;
    if (err == GPG_ERR_NO_ERROR) {
        if (const _gpgme_op_verify_result *result = gpgme_op_verify_result(*ctx); result && result->signatures) {
            isValid = result->signatures->status == GPG_ERR_NO_ERROR;
        }
    }

    gpgme_data_release(sigData);
    gpgme_data_release(textData);
    return isValid;
}

/**
 * @brief Imports a public GPG key file into the GPGME keyring.
 * @param ctx Valid GPGME context.
 * @param keyPath Absolute path to the public key file (e.g. GPG-KEY).
 * @return True if import succeeded, false otherwise.
 */
bool HelperUtils::importGpgKey(const gpgme_ctx_t *ctx, const QString &keyPath) {
    gpgme_data_t keyData = nullptr;
    if (gpgme_data_new_from_file(&keyData, keyPath.toLocal8Bit().constData(), 1) != GPG_ERR_NO_ERROR)
        return false;

    const gpgme_error_t err = gpgme_op_import(*ctx, keyData);
    gpgme_data_release(keyData);

    return (err == GPG_ERR_NO_ERROR);
}

/**
 * @brief Verifies the OpenPGP detached signature using the native GPGME C library.
 * @param ascPath Absolute path to the detached signature (.asc).
 * @param pkgPath Absolute path to the package archive.
 * @param repoName Name of the repository to look up its public GPG-KEY if needed.
 * @return True if the signature is valid, false otherwise.
 */
bool HelperUtils::verifyGpgSignature(const QString &ascPath, const QString &pkgPath, const QString &repoName) {
    static bool gpgmeInitialized = false;
    if (!gpgmeInitialized) {
        gpgme_check_version(nullptr);
        gpgmeInitialized = true;
    }

    gpgme_ctx_t ctx = nullptr;
    if (gpgme_new(&ctx) != GPG_ERR_NO_ERROR)
        return false;

    gpgme_set_protocol(ctx, GPGME_PROTOCOL_OpenPGP);

    bool isValid = executeGpgVerification(&ctx, ascPath, pkgPath);

    if (!isValid) {
        if (const QString repoKeyPath = KLASS_DATABASE + repoName + "/GPG-KEY";
            QFile::exists(repoKeyPath) && importGpgKey(&ctx, repoKeyPath)) {
            isValid = executeGpgVerification(&ctx, ascPath, pkgPath);
        }
    }

    gpgme_release(ctx);
    return isValid;
}

/**
 * @brief Calculates the MD5 hash of a local file.
 * @param filePath The full path to the file.
 * @return A string containing the hexadecimal MD5 hash, or empty if it fails.
 */
QString HelperUtils::calculateLocalMd5(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return {};

    if (QCryptographicHash hash(QCryptographicHash::Md5); hash.addData(&f))
        return hash.result().toHex();

    return {};
}

/**
 * @brief Checks if the socket connection has been interrupted or if a cancellation flag is set.
 * @param socket Pointer to the QLocalSocket instance to check.
 * @param cancelledFlag Output reference set to true if cancellation or disconnection occurs.
 * @return true if the operation is canceled or the socket is disconnected/invalid; false otherwise.
 */
bool HelperUtils::checkSocketCancellation(QLocalSocket *socket, bool &cancelledFlag) {
    if (cancelledFlag)
        return true;

    socket->waitForReadyRead(0);

    if (const QByteArray buffer = socket->readAll(); buffer.contains(Protocol::CANCEL_OPERATION)) {
        cancelledFlag = true;
        return true;
    }
    return false;
}
