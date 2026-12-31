/**
 * @file RepoVerificationManager.hpp
 * @brief Header for managing repository verification settings in klass.conf.
 */

#ifndef REPOVERIFICATIONMANAGER_HPP
#define REPOVERIFICATIONMANAGER_HPP

#include <QByteArray>
#include <QList>
#include <QRegularExpression>
#include <QString>

/**
 * @struct RepoVerificationEntry
 * @brief Holds verification settings for a third-party repository.
 */
struct RepoVerificationEntry {
    QString repo{};
    bool verifySig{true};
    bool verifyChecksumSig{true};
    bool verifyChecksum{true};
    QString preferredChecksum{QStringLiteral("MD5")};

    [[nodiscard]] QString toConfigLine() const;

    [[nodiscard]] QByteArray toIpcPayload() const;

    [[nodiscard]] static bool fromIpcPayload(const QByteArray &payload, RepoVerificationEntry &outEntry);
};

/**
 * @namespace RepoVerificationManager
 * @brief Reads and writes third-party repository verification rules to /etc/klass/klass.conf.
 */
namespace RepoVerificationManager {
    inline const QRegularExpression VERIF_REGEX(
        R"(^VERIFICATION\['([^']+)'\]\s*=\s*\(([^,]+),([^,]+),([^,]+),([^)]+)\)$)");

    [[nodiscard]] QList<RepoVerificationEntry> loadVerifications();

    [[nodiscard]] RepoVerificationEntry getVerification(const QString &repoName);

    bool saveVerification(const RepoVerificationEntry &entry);

    bool removeVerification(const QString &repoName);
}

#endif
