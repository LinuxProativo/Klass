/**
 * @file RepoVerificationManager.cpp
 * @brief Implementation of RepoVerificationEntry and RepoVerificationManager.
 */

#include <RepoUtils.hpp>
#include <RepoVerificationManager.hpp>

/**
 * @brief Formats this verification entry as a klass.conf configuration line.
 * @return Formatted VERIFICATION[...] line.
 */
QString RepoVerificationEntry::toConfigLine() const {
    return QStringLiteral("VERIFICATION['%1']=(%2,%3,%4,%5)")
            .arg(repo,
                 verifySig ? QStringLiteral("true") : QStringLiteral("false"),
                 verifyChecksumSig ? QStringLiteral("true") : QStringLiteral("false"),
                 verifyChecksum ? QStringLiteral("true") : QStringLiteral("false"),
                 preferredChecksum);
}

/**
 * @brief Serializes this verification entry into a comma-delimited UTF-8 IPC payload.
 * @return UTF-8 encoded payload bytes.
 */
QByteArray RepoVerificationEntry::toIpcPayload() const {
    return QStringLiteral("%1,%2,%3,%4,%5")
            .arg(repo,
                 verifySig ? QStringLiteral("true") : QStringLiteral("false"),
                 verifyChecksumSig ? QStringLiteral("true") : QStringLiteral("false"),
                 verifyChecksum ? QStringLiteral("true") : QStringLiteral("false"),
                 preferredChecksum)
            .toUtf8();
}

/**
 * @brief Parses a comma-delimited IPC payload into a RepoVerificationEntry.
 * @param payload Raw UTF-8 payload bytes.
 * @param outEntry Output entry populated on success.
 * @return True if all required fields were present and repo name is non-empty.
 */
bool RepoVerificationEntry::fromIpcPayload(const QByteArray &payload, RepoVerificationEntry &outEntry) {
    const QStringList parts = QString::fromUtf8(payload).trimmed().split(u',');
    if (parts.size() < 5)
        return false;

    const QString repoName = parts.at(0).trimmed();
    if (repoName.isEmpty())
        return false;

    outEntry.repo = repoName;
    outEntry.verifySig = RepoUtils::parseBool(parts.at(1), true);
    outEntry.verifyChecksumSig = RepoUtils::parseBool(parts.at(2), true);
    outEntry.verifyChecksum = RepoUtils::parseBool(parts.at(3), true);
    outEntry.preferredChecksum = parts.at(4).trimmed();
    return true;
}

namespace RepoVerificationManager {
    /**
     * @brief Loads all verification entries from klass.conf.
     * @return List of parsed verification entries.
     */
    QList<RepoVerificationEntry> loadVerifications() {
        const QStringList lines = RepoUtils::readConf();
        QList<RepoVerificationEntry> result;

        for (const QString &line: lines) {
            if (const auto m = VERIF_REGEX.match(line.trimmed()); m.hasMatch()) {
                RepoVerificationEntry entry;
                entry.repo = m.captured(1).trimmed();
                entry.verifySig = RepoUtils::parseBool(m.captured(2), true);
                entry.verifyChecksumSig = RepoUtils::parseBool(m.captured(3), true);
                entry.verifyChecksum = RepoUtils::parseBool(m.captured(4), true);
                entry.preferredChecksum = m.captured(5).trimmed();
                result.append(entry);
            }
        }
        return result;
    }

    /**
     * @brief Retrieves verification settings for a specific repository. Defaults to all true if not set.
     * @param repoName Target repository name.
     * @return Verification entry configured or default values.
     */
    RepoVerificationEntry getVerification(const QString &repoName) {
        for (const auto &entry: loadVerifications()) {
            if (entry.repo == repoName)
                return entry;
        }
        return RepoVerificationEntry{repoName, true, true, true, QStringLiteral("MD5")};
    }

    /**
     * @brief Saves or updates a verification rule under '# Verifications'.
     * @param entry The configuration entry to persist.
     * @return True on success.
     */
    bool saveVerification(const RepoVerificationEntry &entry) {
        const QString targetPrefix = QStringLiteral("VERIFICATION['") + entry.repo + QStringLiteral("']");
        return RepoUtils::setConfigValue(VERIFICATION_HEADER, targetPrefix, entry.toConfigLine());
    }

    /**
     * @brief Removes a verification rule when a repository is deleted.
     * @param repoName The repository name to remove.
     * @return True on success.
     */
    bool removeVerification(const QString &repoName) {
        const QString targetPrefix = QStringLiteral("VERIFICATION['") + repoName + QStringLiteral("']");
        return RepoUtils::removeConfigValue(targetPrefix);
    }
}
