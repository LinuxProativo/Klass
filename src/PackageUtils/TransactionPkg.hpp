/**
 * @file TransactionPkg.hpp
 * @brief Lightweight QtCore-only transaction descriptor and IPC serialization shared between GUI and Helper.
 */

#ifndef TRANSACTIONPKG_HPP
#define TRANSACTIONPKG_HPP

#include <QByteArray>
#include <QList>
#include <QString>

struct TransactionPayload;

/**
 * @struct TransactionPkg
 * @brief Represents a package or SlackBuild queued for download, compilation, installation, or removal.
 */
struct TransactionPkg {
    QString action{};
    QString name{};
    QString version{};
    QString repoName{};
    QString category{};
    QString fullDownloadUrl{};
    QString ascUrl{};
    QString md5sum{};
    QString ascMd5sum{};
    QString sbBaseUrl{};
    QString sbLocation{};
    QString sbFiles{};
    QString sbTag{};
    QString sbEnv{};

    QString dependencyOf{};
    QString previousVersion{};
    QString rulePattern{};
    bool isSlackBuild{false};

    [[nodiscard]] QString toIpcString() const;

    [[nodiscard]] static QByteArray serializeList(const QList<TransactionPkg> &list);

    [[nodiscard]] static TransactionPayload parsePayload(const QByteArray &payload);
};

// CONVERSÃO DE COMPATIBILIDADE
using PendingPkg = TransactionPkg;

/**
 * @struct TransactionPayload
 * @brief Decoded IPC transaction payload containing items and any explicit global SlackBuild env override.
 */
struct TransactionPayload {
    QList<TransactionPkg> items{};
    bool hasGlobalSbEnv{false};
    QString globalSbEnvOverride{};
};

#endif