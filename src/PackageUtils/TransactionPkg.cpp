/**
 * @file TransactionPkg.cpp
 * @brief Implementation of TransactionPkg IPC serialization and deserialization.
 */

#include <QStringList>

#include <TransactionPkg.hpp>

/**
 * @brief Serializes this entry into the pipe-delimited IPC wire format (with Base64-encoded sbEnv).
 * @return Pipe-delimited string representation of the IPC fields.
 */
QString TransactionPkg::toIpcString() const {
    const QString envB64 = QString::fromLatin1(sbEnv.toUtf8().toBase64());
    QString entry;
    entry.reserve(
        name.size() + version.size() + repoName.size() + category.size() + fullDownloadUrl.size() +
        ascUrl.size() + md5sum.size() + ascMd5sum.size() + sbBaseUrl.size() + sbLocation.size() +
        sbFiles.size() + sbTag.size() + envB64.size() + 13);

    entry += name + u'|' + version + u'|' + repoName + u'|';
    entry += category + u'|' + fullDownloadUrl + u'|' + ascUrl + u'|';
    entry += md5sum + u'|' + ascMd5sum + u'|';
    entry += sbBaseUrl + u'|' + sbLocation + u'|' + sbFiles + u'|' + sbTag + u'|' + envB64;
    return entry;
}

/**
 * @brief Serializes a list of transaction entries into a comma-delimited UTF-8 IPC payload.
 * @param list List of TransactionPkg entries to serialize.
 * @return UTF-8 encoded payload bytes.
 */
QByteArray TransactionPkg::serializeList(const QList<TransactionPkg> &list) {
    QStringList formatted;
    formatted.reserve(list.size());
    for (const auto &p: list)
        formatted.append(p.toIpcString());
    return formatted.join(u',').toUtf8();
}

/**
 * @brief Parses a full Protocol::TRANSACTION payload into items and optional GLOBAL_SB_ENV override.
 * @param payload Raw UTF-8 payload bytes after the TRANSACTION: prefix.
 * @return Decoded TransactionPayload structure.
 */
TransactionPayload TransactionPkg::parsePayload(const QByteArray &payload) {
    TransactionPayload decoded;
    const QString txPayload = QString::fromUtf8(payload);

    for (const QString &actionBlock: txPayload.split(u';', Qt::SkipEmptyParts)) {
        const int eqIdx = static_cast<int>(actionBlock.indexOf(u'='));
        if (eqIdx <= 0)
            continue;

        const QString actionType = actionBlock.left(eqIdx);
        if (actionType == QLatin1String("GLOBAL_SB_ENV")) {
            decoded.hasGlobalSbEnv = true;
            const QByteArray b64 = actionBlock.mid(eqIdx + 1).toLatin1();
            decoded.globalSbEnvOverride = b64.isEmpty()
                                              ? QString{}
                                              : QString::fromUtf8(QByteArray::fromBase64(b64));
            continue;
        }

        for (const QString &pkgStr: actionBlock.mid(eqIdx + 1).split(u',', Qt::SkipEmptyParts)) {
            const QStringList parts = pkgStr.split(u'|');
            const QByteArray envB64 = parts.value(12).toLatin1();

            TransactionPkg pkg;
            pkg.action = actionType;
            pkg.name = parts.value(0);
            pkg.version = parts.value(1);
            pkg.repoName = parts.value(2);
            pkg.category = parts.value(3);
            pkg.fullDownloadUrl = parts.value(4);
            pkg.ascUrl = parts.value(5);
            pkg.md5sum = parts.value(6);
            pkg.ascMd5sum = parts.value(7);
            pkg.sbBaseUrl = parts.value(8);
            pkg.sbLocation = parts.value(9);
            pkg.sbFiles = parts.value(10);
            pkg.sbTag = parts.value(11);
            pkg.sbEnv = envB64.isEmpty() ? QString{} : QString::fromUtf8(QByteArray::fromBase64(envB64));
            decoded.items.append(std::move(pkg));
        }
    }

    return decoded;
}