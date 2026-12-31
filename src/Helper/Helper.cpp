/**
 * @file Helper.cpp
 * @brief Manages privileged execution requests and communication between the program and helper.
 */

#include <QCoreApplication>
#include <QFileInfo>
#include <QTextStream>

#include <AdminConfigManager.hpp>
#include <Helper.hpp>
#include <HelperProtocol.hpp>
#include <Mirrors.hpp>
#include <RepoVerificationManager.hpp>
#include <RulesManager.hpp>
#include <SlackwareUtils.hpp>
#include <TaskManager.hpp>

#include <sys/socket.h>
#include <unistd.h>

/**
 * @brief Constructs the helper service and initializes the local socket server.
 * @param parent Parent object.
 */
Helper::Helper(QObject *parent) : QObject(parent) {
    helperUtils = new HelperUtils(this);
    server = new QLocalServer(this);
    server->setSocketOptions(QLocalServer::WorldAccessOption | QLocalServer::AbstractNamespaceOption);

    if (!server->listen(qEnvironmentVariable("KLASS_HELPER_SOCKET", Protocol::SOCKET_PATH)))
        QTextStream(stdout) << server->errorString();

    connect(server, &QLocalServer::newConnection, this, [this] {
        if (clientSocket) {
            auto *socket = server->nextPendingConnection();
            socket->disconnectFromServer();
            socket->deleteLater();
            QTextStream(stdout) << "Rejected second connection";
            return;
        }

        clientSocket = server->nextPendingConnection();

        if (!validateClient(clientSocket)) {
            clientSocket->disconnectFromServer();
            clientSocket->deleteLater();
            clientSocket = nullptr;
            return;
        }

        auto *task = new TaskManager(clientSocket, clientSocket);

        connect(clientSocket, &QLocalSocket::readyRead, this, [task, this] {
            QByteArray payload;
            for (const QByteArray data = clientSocket->readAll();
                 const QByteArray &rawCmd: data.split(Protocol::SEP)) {
                const QByteArray raw = rawCmd.trimmed();
                if (raw.isEmpty()) continue;

                if (raw == Protocol::CANCEL) {
                    task->cancelCommand();
                } else if (raw == Protocol::QUIT) {
                    QCoreApplication::quit();
                } else if (raw == Protocol::CANCEL_OPERATION) {
                    helperUtils->setOperationCancelled(true);
                } else if (raw == Protocol::UPDATE) {
                    helperUtils->setOperationCancelled(false);
                    helperUtils->performUpdate(clientSocket, false);
                } else if (raw == Protocol::UPDATE_RESUME) {
                    helperUtils->setOperationCancelled(false);
                    helperUtils->performUpdate(clientSocket, true);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_MIRROR, payload)) {
                    if (Mirrors::setActive(QString::fromUtf8(payload).trimmed()))
                        clientSocket->write(Protocol::MIRROR_UPDATED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to update mirror" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::ENABLE_REPOS, payload)) {
                    bool anyOk = false;
                    for (const QString &part: QString::fromUtf8(payload).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const int sep = static_cast<int>(part.indexOf('='));
                        if (sep > 0 && Mirrors::enable({part.left(sep), part.mid(sep + 1)}))
                            anyOk = true;
                    }
                    if (anyOk) clientSocket->write(Protocol::REPOS_ENABLED + Protocol::SEP);
                    else clientSocket->write(Protocol::ERROR + "Failed to enable repo" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_SLACKBUILD_MIRROR, payload)) {
                    if (Mirrors::setActiveSlackBuild(QString::fromUtf8(payload).trimmed()))
                        clientSocket->write(Protocol::SLACKBUILD_MIRROR_UPDATED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to update SlackBuild mirror" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::ENABLE_SLACKBUILD_REPOS, payload)) {
                    bool anyOk = false;
                    for (const QString &part: QString::fromUtf8(payload).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const int sep = static_cast<int>(part.indexOf('='));
                        if (sep <= 0) continue;
                        const QString name = part.left(sep);
                        const QString rest = part.mid(sep + 1);
                        const int tagSep = static_cast<int>(rest.indexOf('|'));
                        const QString url = tagSep != -1 ? rest.left(tagSep) : rest;
                        const QString tag = tagSep != -1 ? rest.mid(tagSep + 1) : QString{};
                        if (Mirrors::enableSlackBuild({name, url, tag}))
                            anyOk = true;
                    }
                    if (anyOk) clientSocket->write(Protocol::SLACKBUILD_REPOS_ENABLED + Protocol::SEP);
                    else clientSocket->write(Protocol::ERROR + "Failed to enable SlackBuild repo" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::DISABLE_SLACKBUILD_REPOS, payload)) {
                    bool anyOk = false;
                    for (const QString &name: QString::fromUtf8(payload).trimmed().split(';', Qt::SkipEmptyParts)) {
                        RepoVerificationManager::removeVerification(name);
                        if (Mirrors::disableSlackBuild(name))
                            anyOk = true;
                    }
                    if (anyOk) clientSocket->write(Protocol::SLACKBUILD_REPOS_DISABLED + Protocol::SEP);
                    else clientSocket->write(Protocol::ERROR + "Failed to disable SlackBuild repo" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_OFFICIAL_BRANCHES, payload)) {
                    Mirrors::OfficialBranches branches;
                    for (const QString &part: QString::fromUtf8(payload).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const QStringList kv = part.split('=');
                        if (kv.size() < 2) continue;
                        const bool v = kv[1] == QLatin1String("true");
                        if (kv[0] == QLatin1String("pasture")) branches.pasture = v;
                        else if (kv[0] == QLatin1String("testing")) branches.testing = v;
                        else if (kv[0] == QLatin1String("extra")) branches.extra = v;
                    }
                    if (Mirrors::setOfficialBranches(branches))
                        clientSocket->write(Protocol::OFFICIAL_BRANCHES_UPDATED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to update official branches" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_REPO_VERIFICATION, payload)) {
                    const QStringList parts = QString::fromUtf8(payload).trimmed().split(',');
                    const RepoVerificationEntry entry{
                        parts[0],
                        parts[1] == QLatin1String("true"),
                        parts[2] == QLatin1String("true"),
                        parts[3] == QLatin1String("true"),
                        parts[4]
                    };
                    if (RepoVerificationManager::saveVerification(entry))
                        clientSocket->write(Protocol::REPO_VERIFICATION_SAVED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to update repo verification" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::DISABLE_REPOS, payload)) {
                    bool anyOk = false;
                    for (const QString &name: QString::fromUtf8(payload).trimmed().split(';', Qt::SkipEmptyParts)) {
                        RepoVerificationManager::removeVerification(name);
                        if (Mirrors::disable(name))
                            anyOk = true;
                    }
                    if (anyOk) clientSocket->write(Protocol::REPOS_DISABLED + Protocol::SEP);
                    else clientSocket->write(Protocol::ERROR + "Failed to disable repo" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::ADD_RULE, payload)) {
                    if (const QList<RuleEntry> list = RuleEntry::parseList(payload);
                        list.size() != 1 || !RulesManager::addRule(list.first())) {
                        clientSocket->write(Protocol::ERROR + "Failed to add rule" + Protocol::SEP);
                    }
                    clientSocket->write(Protocol::UPDATE_RULES + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::DEL_RULES, payload)) {
                    if (!RulesManager::removeRules(RuleEntry::parseList(payload)))
                        clientSocket->write(Protocol::ERROR + "Failed to remove rules" + Protocol::SEP);
                    clientSocket->write(Protocol::UPDATE_RULES + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::APPLY_RULES, payload)) {
                    const QList<QByteArray> sections = payload.split('\x1F');
                    const QList<RuleEntry> toRemove =
                            !sections.empty() ? RuleEntry::parseList(sections[0]) : QList<RuleEntry>{};
                    const QList<RuleEntry> toAdd =
                            sections.size() >= 2 ? RuleEntry::parseList(sections[1]) : QList<RuleEntry>{};

                    if (!RulesManager::applyRules(toRemove, toAdd))
                        clientSocket->write(Protocol::ERROR + "Failed to apply rules" + Protocol::SEP);
                    clientSocket->write(Protocol::UPDATE_RULES + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::EDIT_RULE, payload)) {
                    if (const QList<QByteArray> sections = payload.split('\x1F'); sections.size() == 2) {
                        const QList<RuleEntry> oldList = RuleEntry::parseList(sections[0]);
                        const QList<RuleEntry> newList = RuleEntry::parseList(sections[1]);
                        if (oldList.size() != 1 || newList.size() != 1 ||
                            !RulesManager::editRule(oldList.first(), newList.first())) {
                            clientSocket->write(Protocol::ERROR + "Failed to edit rule" + Protocol::SEP);
                        }
                    } else {
                        clientSocket->write(Protocol::ERROR + "Invalid edit rule payload" + Protocol::SEP);
                    }
                    clientSocket->write(Protocol::UPDATE_RULES + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::TRANSACTION, payload)) {
                    const QString txPayload = QString::fromUtf8(payload);
                    QList<TransactionPkg> transactionList;
                    bool hasGlobalSbEnv = false;
                    QString globalSbEnvOverride;

                    for (const QString &actionBlock: txPayload.split(';', Qt::SkipEmptyParts)) {
                        const int eqIdx = static_cast<int>(actionBlock.indexOf('='));
                        const QString actionType = actionBlock.left(eqIdx);
                        if (actionType == QLatin1String("GLOBAL_SB_ENV")) {
                            hasGlobalSbEnv = true;
                            const QByteArray b64 = actionBlock.mid(eqIdx + 1).toLatin1();
                            globalSbEnvOverride = b64.isEmpty()
                                                      ? QString{}
                                                      : QString::fromUtf8(QByteArray::fromBase64(b64));
                            continue;
                        }
                        for (const QString &pkgStr: actionBlock.mid(eqIdx + 1).split(',', Qt::SkipEmptyParts)) {
                            const QStringList parts = pkgStr.split('|');
                            const QByteArray envB64 = parts.value(12).toLatin1();
                            transactionList.append({
                                actionType,
                                parts.value(0), parts.value(1), parts.value(2), parts.value(3),
                                parts.value(4), parts.value(5), parts.value(6), parts.value(7),
                                parts.value(8), parts.value(9), parts.value(10), parts.value(11),
                                envB64.isEmpty() ? QString{} : QString::fromUtf8(QByteArray::fromBase64(envB64))
                            });
                        }
                    }

                    helperUtils->setOperationCancelled(false);
                    helperUtils->processTransaction(clientSocket, task, transactionList, hasGlobalSbEnv,
                                                    globalSbEnvOverride);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_ADMIN_CONFIG, payload)) {
                    if (AdminConfigManager::savePayload(QString::fromUtf8(payload).trimmed()))
                        clientSocket->write(Protocol::ADMIN_CONFIG_SAVED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to save admin config" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::RESOLVE_NEW_CONFIG, payload)) {
                    const QString configPayload = QString::fromUtf8(payload).trimmed();
                    bool allOk = true, backupOrig = true;

                    for (const QString &item: configPayload.split(u';', Qt::SkipEmptyParts)) {
                        if (item.startsWith(QLatin1String("BACKUP="))) {
                            backupOrig = (item.mid(7).trimmed() == QLatin1String("1"));
                            continue;
                        }

                        const QStringList parts = item.split(u'|');
                        const QString &action = parts[0], &newPath = parts[1];

                        if (!newPath.startsWith(QLatin1String("/etc/")) || !newPath.endsWith(QLatin1String(".new")))
                            continue;

                        const QString origPath = newPath.chopped(4);

                        if (action == QLatin1String("OVERWRITE")) {
                            if (backupOrig) {
                                const QString backupPath = origPath + QStringLiteral(".orig");
                                if (QFile::exists(origPath)) {
                                    QFile::remove(backupPath);
                                    if (!QFile::rename(origPath, backupPath))
                                        allOk = false;
                                }
                            } else {
                                if (QFile::exists(origPath))
                                    QFile::remove(origPath);
                            }

                            if (!QFile::rename(newPath, origPath))
                                allOk = false;
                        } else if (action == QLatin1String("REMOVE")) {
                            if (!QFile::remove(newPath))
                                allOk = false;
                        }
                    }

                    if (!allOk)
                        clientSocket->write(Protocol::ERROR + "Failed to update conf files" + Protocol::SEP);
                    clientSocket->write(Protocol::RESOLVE_NEW_CONFIG_DONE + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::READ_CONFIG_FILES, payload)) {
                    const QStringList parts = QString::fromUtf8(payload).trimmed().split(u'|');
                    const QString &oldPath = parts[0], &newPath = parts[1];

                    if (newPath.startsWith(QLatin1String("/etc/")) &&
                        (oldPath.isEmpty() || oldPath.startsWith(QLatin1String("/etc/")))) {
                        QByteArray oldContent, newContent;

                        if (QFile fOld(oldPath); fOld.open(QIODevice::ReadOnly))
                            oldContent = fOld.readAll();

                        if (QFile fNew(newPath); fNew.open(QIODevice::ReadOnly))
                            newContent = fNew.readAll();

                        const QByteArray resp = Protocol::ROOT_CONFIG_DATA + oldContent.toBase64() + "|" +
                                                newContent.toBase64() + "|" + oldPath.toUtf8() + "|" +
                                                newPath.toUtf8() + Protocol::SEP;

                        clientSocket->write(resp);
                    }
                } else if (Protocol::matchPrefix(raw, Protocol::INPUT, payload)) {
                    task->sendInput(payload);
                }
                clientSocket->write(Protocol::LOG + "Process completed successfully" + Protocol::SEP);
            }
        });

        connect(clientSocket, &QLocalSocket::disconnected, qApp, [this] {
            clientSocket->deleteLater();
            clientSocket = nullptr;
            QCoreApplication::quit();
        });
    });
    QTextStream(stdout) << "Helper Running";
}

/**
 * Destructor for Helper
 */
Helper::~Helper() {
    helperUtils->setOperationCancelled(true);

    if (clientSocket) {
        clientSocket->disconnectFromServer();
        clientSocket->abort();
    }

    server->close();
}

/**
 * @brief Validates whether the connected client is authorized.
 * @param socket Client socket.
 * @return True if the client is trusted.
 */
bool Helper::validateClient(const QLocalSocket *socket) {
    if (!socket)
        return false;

    const qintptr fd = socket->socketDescriptor();
    if (fd < 0)
        return false;

    ucred cred{};
    socklen_t len = sizeof(cred);

    if (getsockopt(static_cast<int>(fd), SOL_SOCKET, SO_PEERCRED, &cred, &len) != 0) {
        QTextStream(stdout) << "SO_PEERCRED failed: " << strerror(errno);
        return false;
    }

    if (cred.pid <= 0 || cred.uid == 0 || geteuid() != 0) {
        QTextStream(stdout) << "Client or Helper rejected";
        return false;
    }

    const QString exe = QFileInfo(QString("/proc/%1/exe").arg(cred.pid)).canonicalFilePath();
    if (exe != QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath()) {
        QTextStream(stdout) << "Rejected executable: " << exe;
        return false;
    }

    return true;
}
