/**
 * @file Mirrors.cpp
 * @brief Namespace responsible for managing and parsing repository mirror files and URLs.
 */

#include <QDir>
#include <QFile>
#include <QRegularExpression>

#include <Debug.hpp>
#include <DefaultPath.hpp>
#include <Mirrors.hpp>
#include <SettingsManager.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

namespace Mirrors {
    /**
     * @brief Serializes official branch toggles into a semicolon-delimited UTF-8 IPC payload.
     * @return UTF-8 encoded payload bytes.
     */
    QByteArray OfficialBranches::toIpcPayload() const {
        return QStringLiteral("pasture=%1;testing=%2;extra=%3")
                .arg(pasture ? QStringLiteral("true") : QStringLiteral("false"),
                     testing ? QStringLiteral("true") : QStringLiteral("false"),
                     extra ? QStringLiteral("true") : QStringLiteral("false"))
                .toUtf8();
    }

    /**
     * @brief Parses official branch toggles from a semicolon-delimited UTF-8 IPC payload.
     * @param payload Raw UTF-8 payload bytes.
     * @return Parsed OfficialBranches structure.
     */
    OfficialBranches OfficialBranches::fromIpcPayload(const QByteArray &payload) {
        OfficialBranches branches;
        for (const QString &part: QString::fromUtf8(payload).trimmed().split(u';', Qt::SkipEmptyParts)) {
            const QStringList kv = part.split(u'=');
            if (kv.size() < 2)
                continue;

            const bool value = RepoUtils::parseBool(kv.at(1));
            if (kv.at(0) == QLatin1String("pasture"))
                branches.pasture = value;
            else if (kv.at(0) == QLatin1String("testing"))
                branches.testing = value;
            else if (kv.at(0) == QLatin1String("extra"))
                branches.extra = value;
        }
        return branches;
    }

    /**
     * @brief Serializes a list of third-party repository entries into a semicolon-delimited UTF-8 IPC payload.
     * @param entries Entries to serialize.
     * @return UTF-8 encoded payload bytes.
     */
    QByteArray MirrorPlusEntry::serializeList(const QList<MirrorPlusEntry> &entries) {
        QStringList parts;
        parts.reserve(entries.size());
        for (const auto &entry: entries)
            parts.append(entry.toIpcString());
        return parts.join(u';').toUtf8();
    }

    /**
     * @brief Parses third-party repository entries from a semicolon-delimited UTF-8 IPC payload.
     * @param payload Raw UTF-8 payload bytes.
     * @return Parsed list of MirrorPlusEntry records.
     */
    QList<MirrorPlusEntry> MirrorPlusEntry::parseList(const QByteArray &payload) {
        QList<MirrorPlusEntry> list;
        for (const QString &part: QString::fromUtf8(payload).trimmed().split(u';', Qt::SkipEmptyParts)) {
            if (const int sep = static_cast<int>(part.indexOf(u'=')); sep > 0)
                list.append({part.left(sep), part.mid(sep + 1)});
        }
        return list;
    }

    /**
     * @brief Serializes a list of SlackBuild repository entries into a semicolon-delimited UTF-8 IPC payload.
     * @param entries Entries to serialize.
     * @return UTF-8 encoded payload bytes.
     */
    QByteArray SlackBuildRepoEntry::serializeList(const QList<SlackBuildRepoEntry> &entries) {
        QStringList parts;
        parts.reserve(entries.size());
        for (const auto &entry: entries)
            parts.append(entry.toIpcString());
        return parts.join(u';').toUtf8();
    }

    /**
     * @brief Parses SlackBuild repository entries from a semicolon-delimited UTF-8 IPC payload.
     * @param payload Raw UTF-8 payload bytes.
     * @return Parsed list of SlackBuildRepoEntry records.
     */
    QList<SlackBuildRepoEntry> SlackBuildRepoEntry::parseList(const QByteArray &payload) {
        QList<SlackBuildRepoEntry> list;
        for (const QString &part: QString::fromUtf8(payload).trimmed().split(u';', Qt::SkipEmptyParts)) {
            const int sep = static_cast<int>(part.indexOf(u'='));
            if (sep <= 0)
                continue;

            const QString name = part.left(sep);
            const QString rest = part.mid(sep + 1);
            const int tagSep = static_cast<int>(rest.indexOf(u'|'));
            const QString url = tagSep != -1 ? rest.left(tagSep) : rest;
            const QString tag = tagSep != -1 ? rest.mid(tagSep + 1) : QString{};
            list.append({name, url, tag});
        }
        return list;
    }

    /**
     * @brief Parses a line from the mirrors file.
     * @param raw Raw line read from the file.
     * @param outUrl URL extracted from the line.
     * @return True if the line contains a valid URL.
     */
    bool parseMirrorLine(const QString &raw, QString &outUrl) {
        QStringView l = QStringView(raw).trimmed();
        if (l.isEmpty())
            return false;

        if (l.startsWith(u'#'))
            l = l.mid(1).trimmed();

        if (!l.contains(u"://") || l.contains(u": ") || l.contains(u"file:") || l.contains(u"cdrom:"))
            return false;

        outUrl = l.toString();
        return true;
    }

    /**
     * @brief Lists every mirror entry present in the mirrors file for the current version/arch combination.
     * @return Ordered list of MirrorEntry structs.
     */
    QList<MirrorEntry> listAll() {
        QFile file(SLACKPKG_MIRRORS);
        if (!file.open(QIODevice::ReadOnly))
            return {};

        const QString fileContent = QString::fromUtf8(file.readAll());
        file.close();

        QList<MirrorEntry> result;
        auto currentCountry = QStringLiteral("GLOBAL");
        const bool isCurrent = detectChannel() == Channel::Current;
        const QString version = QSysInfo::productVersion();
        static const QRegularExpression re(R"(\(([A-Z]{2})\))");

        for (const auto lines = qTokenize(fileContent, u'\n'); QStringView line: lines) {
            const QStringView trimmed = line.trimmed();
            if (trimmed.isEmpty())
                continue;

            if (trimmed.startsWith(u'#') && !trimmed.contains(u"://")) {
                if (const auto m = re.match(trimmed.toString()); m.hasMatch())
                    currentCountry = m.captured(1);
                continue;
            }

            QString url;
            if (!parseMirrorLine(trimmed.toString(), url))
                continue;

            if (const bool hasCurrent = url.contains(u"current", Qt::CaseInsensitive); isCurrent != hasCurrent)
                continue;

            if (!isCurrent && !url.contains(version, Qt::CaseInsensitive))
                continue;

            result.append(MirrorEntry{std::move(url), currentCountry});
        }
        return result;
    }

    /**
     * @brief Returns the active mirror querying klass.conf.
     * @return The active mirror found in klass.conf or an empty entry.
     */
    MirrorEntry activeOne() {
        if (const QString url = RepoUtils::readConfigValue(QStringLiteral("OFFICIAL_MIRROR=")); !url.isEmpty())
            return {url, QStringLiteral("GLOBAL")};
        return {};
    }

    /**
     * @brief Sets or clears the official SlackBuild repository URL under '# SlackBuilds' in klass.conf.
     * @param url Full repository URL, or empty string to remove it and purge its database cache.
     * @return True on success, false on I/O error.
     */
    bool setActiveSlackBuild(const QString &url) {
        const QString trimmed = url.trimmed();
        if (trimmed.isEmpty()) {
            if (!RepoUtils::removeConfigValue(QStringLiteral("SLACKBUILD_MIRROR=")))
                return false;

            if (QDir sbDir(KLASS_SLACKBUILDS_DB + SLACKBUILD_OFFICIAL); sbDir.exists())
                return sbDir.removeRecursively();

            return true;
        }

        const QString targetLine = QStringLiteral("SLACKBUILD_MIRROR=") + trimmed;
        return RepoUtils::setConfigValue(SLACKBUILD_HEADER, QStringLiteral("SLACKBUILD_MIRROR="), targetLine);
    }

    /**
     * @brief Returns all active third-party SlackBuild repository entries from klass.conf.
     * @return List of active third-party SlackBuild repositories with optional build tags.
     */
    QList<SlackBuildRepoEntry> listActiveSlackBuilds() {
        const QStringList lines = RepoUtils::readConf();
        QList<SlackBuildRepoEntry> result;

        static const QRegularExpression re(R"(^SLACKBUILD_THIRD\['([^']+)'\]\s*=\s*(.+)$)");

        for (const QString &line: lines) {
            if (const QRegularExpressionMatch m = re.match(line.trimmed()); m.hasMatch()) {
                const QString val = m.captured(2).trimmed();
                if (const int sep = static_cast<int>(val.indexOf(u'|')); sep != -1) {
                    result.append({m.captured(1), val.left(sep).trimmed(), val.mid(sep + 1).trimmed()});
                } else {
                    result.append({m.captured(1), val, {}});
                }
            }
        }

        return result;
    }

    /**
     * @brief Enables or updates a third-party SlackBuild repository entry under '# SlackBuilds' in klass.conf.
     * @param entry Repository name, URL, and optional build tag to persist.
     * @return True on success.
     */
    bool enableSlackBuild(const SlackBuildRepoEntry &entry) {
        const QString targetKey = QStringLiteral("SLACKBUILD_THIRD['") + entry.name + QStringLiteral("']");
        const QString cleanTag = entry.tag.trimmed();
        const QString val = cleanTag.isEmpty()
                                ? entry.url.trimmed()
                                : QStringLiteral("%1|%2").arg(entry.url.trimmed(), cleanTag);
        const QString activeLine = targetKey + QLatin1Char('=') + val;
        return RepoUtils::setConfigValue(SLACKBUILD_HEADER, targetKey, activeLine);
    }

    /**
     * @brief Disables a third-party SlackBuild repository, removing it from klass.conf and purging its database cache.
     * @param name Repository name to remove.
     * @return True on success.
     */
    bool disableSlackBuild(const QString &name) {
        const QString targetKey = QStringLiteral("SLACKBUILD_THIRD['") + name + QStringLiteral("']");
        if (!RepoUtils::removeConfigValue(targetKey))
            return false;

        if (QDir repoDir(KLASS_SLACKBUILDS_DB + name); repoDir.exists())
            return repoDir.removeRecursively();

        return true;
    }

    /**
     * @brief Validates if a repository URL is compatible with the local system.
     * @param url The fully-resolved repository URL string to evaluate.
     * @return True if the URL matches the machine environment specifications, false otherwise.
     */
    bool accept(const QString &url) {
        const QString u = url.toLower();
        const bool hasCurrent = u.contains(QStringLiteral("current/")) || u.contains(QStringLiteral("dev/"));
        const bool is64 = RepoUtils::detectArch() == QStringLiteral("x86_64");
        const bool has64 = (u.contains(QStringLiteral("x86_64")) || u.contains(QStringLiteral("slackware64")) ||
                            u.contains(QStringLiteral("multilib"))) && !u.contains(QStringLiteral("armv7hl")) &&
                           !u.contains(QStringLiteral("aarch64"));
        const bool has32 = (u.contains(QStringLiteral("x86/")) || u.contains(QStringLiteral("i486/")) ||
                            u.contains(QStringLiteral("i586/")) || u.contains(QStringLiteral("i686/"))) &&
                           !u.contains(QStringLiteral("slackware64")) && !u.contains(QStringLiteral("multilib")) &&
                           !u.contains(QStringLiteral("armv7hl")) && !u.contains(QStringLiteral("aarch64"));

        if (detectChannel() == Channel::Current) {
            if (!hasCurrent)
                return false;

            if (is64)
                return !has32 && has64;

            return !has64;
        }

        if (hasCurrent)
            return false;

        if (is64) {
            if (has32 || !has64)
                return false;
        } else {
            if (has64)
                return false;
        }

        const QStringList parts = QSysInfo::productVersion().split(u'.');
        if (const QString &systemVer = parts.first(); !u.contains(systemVer))
            return false;

        return true;
    }

    /**
     * @brief Parses valid third-party mirrors cataloged in the local directory.
     * @return Compatible repositories with fully-resolved URLs.
     */
    QList<MirrorPlusEntry> catalogue() {
        QList<MirrorPlusEntry> result;
        QFile file(DefaultPath::defaultPath("mirrors/valid_mirrors.txt"));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return result;

        QTextStream in(&file);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.isEmpty())
                continue;

            const QStringList parts = line.split(QLatin1String(" : "));
            if (parts.size() < 2)
                continue;

            const QString name = parts[0].trimmed();
            if (const QString url = parts[1].trimmed(); accept(url))
                result.append({name, url});
        }
        return result;
    }

    /**
     * @brief Returns the currently active THIRDMIRROR entries from klass.conf.
     * @return List of active third-party repositories.
     */
    QList<MirrorPlusEntry> listActive() {
        const QStringList lines = RepoUtils::readConf();
        QList<MirrorPlusEntry> result;

        static const QRegularExpression re(R"(^THIRDMIRROR\['([^']+)'\]\s*=\s*(.+)$)");

        for (const QString &line: lines) {
            if (const QRegularExpressionMatch m = re.match(line.trimmed()); m.hasMatch())
                result.append({m.captured(1), m.captured(2).trimmed()});
        }

        return result;
    }

    /**
     * @brief Enables or updates a repository entry under the '# Third Mirrors' section.
     * @param entry Repository data to enable or update.
     * @return True on success.
     */
    bool enable(const MirrorPlusEntry &entry) {
        const QString targetKey = QStringLiteral("THIRDMIRROR['") + entry.name + QStringLiteral("']");
        const QString activeLine = targetKey + QLatin1Char('=') + entry.url;
        return RepoUtils::setConfigValue(THIRD_HEADER, targetKey, activeLine);
    }

    /**
     * @brief Disables a repository by removing its entry completely from klass.conf and removing its cached files.
     * @param name Repository name to remove.
     * @return True on success.
     */
    bool disable(const QString &name) {
        const QString targetKey = QStringLiteral("THIRDMIRROR['") + name + QStringLiteral("']");
        if (!RepoUtils::removeConfigValue(targetKey))
            return false;

        if (QDir repoDir(KLASS_DATABASE + name); repoDir.exists())
            return repoDir.removeRecursively();

        return true;
    }

    /**
     * @brief Detects whether the system is running -current or a stable release.
     * @return Channel::Current, Channel::Stable or Channel::Unknown.
     */
    Channel detectChannel() {
        const QSettings osRelease(QStringLiteral("/etc/os-release"), QSettings::IniFormat);
        const QString value = osRelease.value(QStringLiteral("VERSION_CODENAME")).toString().toLower();

        if (value == QStringLiteral("current"))
            return Channel::Current;

        return value == QStringLiteral("stable") ? Channel::Stable : Channel::Unknown;
    }

    /**
     * @brief Checks online if any active repository or SlackBuild repository has metadata updates available.
     * @param cancelCheck Optional callback to abort network polling promptly.
     * @return True if any remote repository log is newer than the local cache, false otherwise.
     */
    bool isUpdateRequired(const std::function<bool()> &cancelCheck) {
        struct CheckTarget {
            QString name;
            QString url;
            QString dbRoot;
        };

        QList<CheckTarget> repos;
        const SettingsManager sm;

        if (const auto [url, country] = activeOne(); !url.isEmpty())
            repos.append({SLACK_OFICIAL, url, KLASS_DATABASE});

        if (!sm.checkOnlyOfficialUpdates()) {
            for (const auto &entry: listActive())
                repos.append({entry.name, entry.url, KLASS_DATABASE});
        }

        if (const QString sbUrl = activeSlackBuild(); !sbUrl.isEmpty())
            repos.append({SLACKBUILD_OFFICIAL, sbUrl, KLASS_SLACKBUILDS_DB});

        if (!sm.checkOnlyOfficialUpdates()) {
            for (const auto &entry: listActiveSlackBuilds())
                repos.append({entry.name, entry.url, KLASS_SLACKBUILDS_DB});
        }

        QNetworkAccessManager nam;

        for (const auto &[name, url, dbRoot]: repos) {
            if (cancelCheck && cancelCheck())
                return false;

            const QStringView modifier = url.contains(u"multilib") ? u"../" : url.contains(u"alien") ? u"../../" : u"";

            QString fullUrl = url;
            if (!fullUrl.endsWith(u'/'))
                fullUrl.append(u'/');
            fullUrl.append(modifier).append(QStringLiteral("ChangeLog.txt"));

            const auto res = Utils::download(QUrl(fullUrl), {}, "bytes=0-255", cancelCheck, &nam);
            if (cancelCheck && cancelCheck())
                return false;

            if (!res.success || res.data.isEmpty())
                continue;

            const QString remoteTimestamp = extractTimestamp(QString::fromUtf8(res.data));
            if (remoteTimestamp.isEmpty())
                continue;

            QFile local(dbRoot + name + QStringLiteral("/ChangeLog.txt"));
            if (!local.open(QIODevice::ReadOnly | QIODevice::Text))
                return true;

            const QString localTimestamp = extractTimestamp(QString::fromUtf8(local.read(1024)));
            local.close();

            if (localTimestamp.isEmpty() || remoteTimestamp != localTimestamp) {
                Debug::msg("Update Available in " + name, "RepoUtils", {remoteTimestamp, DColor::Yellow});
                return true;
            }
            Debug::msg("Repository up to date: " + name, "RepoUtils", {localTimestamp, DColor::Green});
        }
        return false;
    }

    /**
     * @brief Loads the active state for official sub-branches (Pasture, Testing, Extra) from klass.conf.
     * @return An OfficialBranches struct representing the enabled state of each sub-branch.
     */
    OfficialBranches loadOfficialBranches() {
        OfficialBranches branches;

        QFile file(CONFIG_PATH);
        if (!file.exists()) {
            RepoUtils::readConf();
            return branches;
        }

        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return branches;

        constexpr QByteArrayView pastureKey("OFFICIAL_PASTURE=");
        constexpr QByteArrayView testingKey("OFFICIAL_TESTING=");
        constexpr QByteArrayView extraKey("OFFICIAL_EXTRA=");

        int foundMask = 0;
        while (!file.atEnd()) {
            const QByteArray trimmed = file.readLine().trimmed();
            if (trimmed.isEmpty() || trimmed.startsWith('#'))
                continue;

            if (!(foundMask & 1) && trimmed.startsWith(pastureKey)) {
                branches.pasture = RepoUtils::parseBool(QString::fromUtf8(trimmed.mid(pastureKey.size())));
                foundMask |= 1;
            } else if (!(foundMask & 2) && trimmed.startsWith(testingKey)) {
                branches.testing = RepoUtils::parseBool(QString::fromUtf8(trimmed.mid(testingKey.size())));
                foundMask |= 2;
            } else if (!(foundMask & 4) && trimmed.startsWith(extraKey)) {
                branches.extra = RepoUtils::parseBool(QString::fromUtf8(trimmed.mid(extraKey.size())));
                foundMask |= 4;
            }

            if (foundMask == 0b111)
                break;
        }

        return branches;
    }

    /**
     * @brief Writes official branches state under '# Official Repo' in klass.conf and cleans disabled repo directories.
     * @param branches An OfficialBranches struct containing the updated state.
     * @return True on success.
     */
    bool setOfficialBranches(const OfficialBranches &branches) {
        const auto targets = SlackUtils::officialBranchTargets(branches.pasture, branches.testing, branches.extra);

        for (const auto &[key, enabled, dirName]: targets) {
            if (!enabled) {
                if (QDir dir(KLASS_DATABASE + dirName); dir.exists())
                    dir.removeRecursively();
            }
        }

        QStringList lines = RepoUtils::readConf();

        for (const auto &[key, enabled, dirName]: targets) {
            const QString keyPrefix = key + u'=';
            const QString newLine = keyPrefix + (enabled ? QStringLiteral("true") : QStringLiteral("false"));
            bool updated = false;

            for (QString &line: lines) {
                if (line.trimmed().startsWith(keyPrefix)) {
                    line = newLine;
                    updated = true;
                    break;
                }
            }

            if (!updated) {
                if (const int idx = static_cast<int>(lines.indexOf(OFFICIAL_HEADER)); idx != -1)
                    lines.insert(idx + 1, newLine);
                else
                    lines.append(newLine);
            }
        }

        return RepoUtils::writeConf(lines);
    }

    /**
     * @brief Extracts the first non-decorative timestamp line from a ChangeLog buffer.
     * @param text Raw ChangeLog content.
     * @return The trimmed timestamp line, or an empty QString if none found.
     */
    QString extractTimestamp(const QString &text) {
        for (const auto lines = qTokenize(text, u'\n'); QStringView line: lines) {
            if (const QStringView l = line.trimmed(); !l.isEmpty() && !l.startsWith(u'+') && !l.startsWith(u'='))
                return l.toString();
        }
        return {};
    }
}
