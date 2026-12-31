/**
 * @file HelperUtils.hpp
 * @brief Header for root operations.
 */

#ifndef HELPERUTILS_HPP
#define HELPERUTILS_HPP

#include <QSet>

#include <TaskManager.hpp>
#include <Utils.hpp>

#include <gpgme.h>

/**
 * @struct TransactionPkg
 * @brief Represents a package or SlackBuild prepared for download, compilation, and installation inside the Helper context.
 */
struct TransactionPkg {
    QString action{};
    QString name{};
    QString version{};
    QString repo{};
    QString category{};
    QString url{};
    QString ascUrl{};
    QString md5{};
    QString ascMd5{};
    QString sbBaseUrl{};
    QString sbLocation{};
    QString sbFiles{};
    QString sbTag{};
    QString sbEnv{};
};

/**
 * @class HelperUtils
 * @brief Provides utility methods and background tasks for package management operations.
 */
class HelperUtils : QObject {
    Q_OBJECT

public:
    explicit HelperUtils(QObject *parent = nullptr) : QObject(parent) {}

    void performUpdate(QLocalSocket *socket, bool resume = false);

    void processTransaction(QLocalSocket *socket, TaskManager *task, const QList<TransactionPkg> &pkgs,
                            bool hasGlobalSbEnv = false, const QString &globalSbEnvOverride = {});

    void setOperationCancelled(const bool u) { operationCancelled = u; }

    static bool checkSocketCancellation(QLocalSocket *socket, bool &cancelledFlag);

private:
    static QString networkErrorDetail(const DownloadResult &res) {
        return !res.errorString.isEmpty() ? res.errorString : QStringLiteral("Network error (%1)").arg(res.error);
    }

    static QString calculateLocalMd5(const QString &filePath);

    static bool executeGpgVerification(const gpgme_ctx_t *ctx, const QString &ascPath, const QString &pkgPath);

    static bool importGpgKey(const gpgme_ctx_t *ctx, const QString &keyPath);

    static bool verifyGpgSignature(const QString &ascPath, const QString &pkgPath, const QString &repoName);

    [[nodiscard]] static bool isProtectedEnvKey(const QString &key);

    [[nodiscard]] static QList<QPair<QString, QString> > parseEnvVars(const QString &rawEnv);

    static void mergeEnvVar(QList<QPair<QString, QString> > &envList, const QString &key, const QString &value);

    bool processSlackBuildPkg(QLocalSocket *socket, TaskManager *task, const TransactionPkg &pkg,
                              bool globalVerifyChecksum, bool keepCache, const QString &globalSbEnv,
                              QString &outErrorMsg);

    QSet<QString> completedUpdateRepos{};
    bool operationCancelled{false};
};

#endif
