/**
 * @file Helper.cpp
 * @brief Manages privileged execution requests and communication between the program and helper.
 */

#include <QCoreApplication>
#include <QFileInfo>
#include <QTextStream>

#include <AdminConfigManager.hpp>
#include <Helper.hpp>
#include <Mirrors.hpp>
#include <RepoVerificationManager.hpp>
#include <RulesManager.hpp>
#include <SlackwareDefines.hpp>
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

    if (!server->listen(qEnvironmentVariable("KLASS_HELPER_SOCKET", QString::fromLatin1(SOCKET_PATH))))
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
            for (const QByteArray data = clientSocket->readAll(); const QByteArray &rawCmd: data.split(SEP)) {
                const QByteArray raw = rawCmd.trimmed();
                if (raw.isEmpty()) continue;

                if (raw == "CANCEL") {
                    task->cancelCommand();
                } else if (raw == "QUIT") {
                    QCoreApplication::quit();
                } else if (raw == "CANCEL_OPERATION") {
                    helperUtils->setOperationCancelled(true);
                } else if (raw == "UPDATE") {
                    helperUtils->setOperationCancelled(false);
                    helperUtils->performUpdate(clientSocket);
                } else if (raw.startsWith("SETMIRROR:")) {
                    if (Mirrors::setActive(QString::fromUtf8(raw.mid(10)).trimmed()))
                        clientSocket->write(QByteArray("MIRROR_UPDATED") + SEP);
                    else
                        clientSocket->write(QByteArray(ERROR) + "Failed to update mirror" + SEP);
                } else if (raw.startsWith("ENABLEREPOS:")) {
                    bool allOk = true;
                    bool anyOk = false;
                    for (const QString &part: QString::fromUtf8(raw.mid(12)).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const int sep = static_cast<int>(part.indexOf('='));
                        if (Mirrors::enable({part.left(sep), part.mid(sep + 1)}))
                            anyOk = true;
                        else
                            allOk = false;
                    }
                    if (anyOk)
                        clientSocket->write(QByteArray("REPOS_ENABLED") + SEP);
                    if (!allOk)
                        clientSocket->write(QByteArray(ERROR) + "Failed to enable repo" + SEP);
                } else if (raw.startsWith("SETOFFICIALBRANCHES:")) {
                    Mirrors::OfficialBranches branches;
                    for (const QString &part: QString::fromUtf8(raw.mid(20)).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const QStringList kv = part.split('=');
                        if (kv.size() < 2) continue;
                        const bool v = kv[1] == QLatin1String("true");
                        if (kv[0] == QLatin1String("pasture")) branches.pasture = v;
                        else if (kv[0] == QLatin1String("testing")) branches.testing = v;
                        else if (kv[0] == QLatin1String("extra")) branches.extra = v;
                    }
                    if (Mirrors::setOfficialBranches(branches))
                        clientSocket->write(QByteArray("OFFICIAL_BRANCHES_UPDATED") + SEP);
                    else
                        clientSocket->write(QByteArray(ERROR) + "Failed to update official branches" + SEP);
                } else if (raw.startsWith("SETREPOVERIFICATION:")) {
                    const QStringList parts = QString::fromUtf8(raw.mid(20)).trimmed().split(',');
                    const RepoVerificationEntry entry{
                        parts[0],
                        parts[1] == QLatin1String("true"),
                        parts[2] == QLatin1String("true"),
                        parts[3] == QLatin1String("true"),
                        parts[4]
                    };
                    if (RepoVerificationManager::saveVerification(entry))
                        clientSocket->write(QByteArray("REPO_VERIFICATION_SAVED") + SEP);
                    else
                        clientSocket->write(QByteArray(ERROR) + "Failed to update repo verification" + SEP);
                } else if (raw.startsWith("DISABLEREPOS:")) {
                    bool allOk = true;
                    bool anyOk = false;
                    for (const QString &name: QString::fromUtf8(raw.mid(13)).trimmed().split(';', Qt::SkipEmptyParts)) {
                        RepoVerificationManager::removeVerification(name);
                        if (Mirrors::disable(name))
                            anyOk = true;
                        else
                            allOk = false;
                    }
                    if (anyOk)
                        clientSocket->write(QByteArray("REPOS_DISABLED") + SEP);
                    if (!allOk)
                        clientSocket->write(QByteArray(ERROR) + "Failed to disable repo" + SEP);
                } else if (raw.startsWith("ADDRULE:")) {
                    const QStringList parts = QString::fromUtf8(raw.mid(8)).trimmed().split(',');
                    if (!RulesManager::addRule({parts[0], parts[1], parts[2], parts[3]}))
                        clientSocket->write(QByteArray(ERROR) + "Failed to add rule" + SEP);
                    clientSocket->write(QByteArray("UPDATE_RULES") + SEP);
                } else if (raw.startsWith("ADDRULES:")) {
                    QList<RuleEntry> rulesToAdd;
                    for (const QString &block: QString::fromUtf8(raw.mid(9)).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const QStringList parts = block.split(',');
                        if (parts.size() >= 4)
                            rulesToAdd.append({parts[0], parts[1], parts[2], parts.mid(3).join(',')});
                    }
                    if (!RulesManager::addRules(rulesToAdd))
                        clientSocket->write(QByteArray(ERROR) + "Failed to add rules" + SEP);
                    clientSocket->write(QByteArray("UPDATE_RULES") + SEP);
                } else if (raw.startsWith("DELRULES:")) {
                    QList<RuleEntry> rulesToRemove;
                    for (const QString &block: QString::fromUtf8(raw.mid(9)).trimmed().split(';', Qt::SkipEmptyParts)) {
                        const QStringList parts = block.split(',');
                        rulesToRemove.append({parts[0], parts[1], parts[2], parts[3]});
                    }
                    if (!RulesManager::removeRules(rulesToRemove))
                        clientSocket->write(QByteArray(ERROR) + "Failed to remove rules" + SEP);
                    clientSocket->write(QByteArray("UPDATE_RULES") + SEP);
                } else if (raw.startsWith("EDITRULE:")) {
                    const QStringList tuples = QString::fromUtf8(raw.mid(9)).trimmed().split('|');
                    const QStringList oldParts = tuples[0].split(',');
                    const QStringList newParts = tuples[1].split(',');
                    const RuleEntry oldRule{oldParts[0], oldParts[1], oldParts[2], oldParts[3]};
                    const RuleEntry newRule{newParts[0], newParts[1], newParts[2], newParts[3]};
                    if (!RulesManager::editRule(oldRule, newRule))
                        clientSocket->write(QByteArray(ERROR) + "Failed to edit rule" + SEP);
                    clientSocket->write(QByteArray("UPDATE_RULES") + SEP);
                } else if (raw.startsWith("TRANSACTION:")) {
                    const QString payload = QString::fromUtf8(raw.mid(12));
                    QList<TransactionPkg> transactionList;

                    for (const QString &actionBlock: payload.split(';', Qt::SkipEmptyParts)) {
                        const int eqIdx = static_cast<int>(actionBlock.indexOf('='));
                        const QString actionType = actionBlock.left(eqIdx);
                        for (const QString &pkgStr: actionBlock.mid(eqIdx + 1).split(',', Qt::SkipEmptyParts)) {
                            const QStringList parts = pkgStr.split('|');
                            transactionList.append({
                                actionType, parts[0], parts[1], parts[2],
                                parts[3], parts[4], parts[5], parts[6], parts[7]
                            });
                        }
                    }

                    helperUtils->setOperationCancelled(false);
                    helperUtils->processTransaction(clientSocket, task, transactionList);
                } else if (raw.startsWith("SETADMINCONFIG:")) {
                    if (AdminConfigManager::savePayload(QString::fromUtf8(raw.mid(15)).trimmed()))
                        clientSocket->write(QByteArray("ADMIN_CONFIG_SAVED") + SEP);
                    else
                        clientSocket->write(QByteArray(ERROR) + "Failed to save admin config" + SEP);
                } else if (raw.startsWith("RESOLVENEWCONFIG:")) {
                    const QString payload = QString::fromUtf8(raw.mid(17)).trimmed();
                    bool allOk = true, backupOrig = true;

                    for (const QString &item: payload.split(u';', Qt::SkipEmptyParts)) {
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
                        clientSocket->write(QByteArray(ERROR) + "Failed to update conf files" + SEP);
                    clientSocket->write(QByteArray("RESOLVE_NEW_CONFIG_DONE") + SEP);
                } else if (raw.startsWith("READ_CONFIG_FILES:")) {
                    const QStringList parts = QString::fromUtf8(raw.mid(18)).trimmed().split(u'|');
                    const QString &oldPath = parts[0], &newPath = parts[1];

                    if (newPath.startsWith(QLatin1String("/etc/")) &&
                        (oldPath.isEmpty() || oldPath.startsWith(QLatin1String("/etc/")))) {
                        QByteArray oldContent, newContent;

                        if (QFile fOld(oldPath); fOld.open(QIODevice::ReadOnly))
                            oldContent = fOld.readAll();

                        if (QFile fNew(newPath); fNew.open(QIODevice::ReadOnly))
                            newContent = fNew.readAll();

                        const QByteArray resp = QByteArray("ROOT_CONFIG_DATA:") + oldContent.toBase64() + "|" +
                                                newContent.toBase64() + "|" + oldPath.toUtf8() + "|" +
                                                newPath.toUtf8() + SEP;

                        clientSocket->write(resp);
                    }
                } else if (raw.startsWith(INPUT_CHAR)) {
                    task->sendInput(raw.mid(INPUT_SIZE));
                }
                clientSocket->write(QByteArray(LOG) + "Process completed successfully" + SEP);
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
