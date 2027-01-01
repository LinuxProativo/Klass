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
#include <NewConfigManager.hpp>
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

        connect(clientSocket, &QLocalSocket::readyRead, this, [taskPtr = QPointer<TaskManager>(task), this] {
            if (!clientSocket)
                return;

            QByteArray payload;
            for (const QByteArray data = clientSocket->readAll();
                 const QByteArray &rawCmd: data.split(Protocol::SEP)) {
                if (!clientSocket || !taskPtr)
                    return;

                const QByteArray raw = rawCmd.trimmed();
                if (raw.isEmpty()) continue;

                if (raw == Protocol::CANCEL) {
                    taskPtr->cancelCommand();
                } else if (raw == Protocol::QUIT) {
                    QCoreApplication::quit();
                    return;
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
                    for (const auto &entry: Mirrors::MirrorPlusEntry::parseList(payload)) {
                        if (Mirrors::enable(entry))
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
                    for (const auto &entry: Mirrors::SlackBuildRepoEntry::parseList(payload)) {
                        if (Mirrors::enableSlackBuild(entry))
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
                    if (Mirrors::setOfficialBranches(Mirrors::OfficialBranches::fromIpcPayload(payload)))
                        clientSocket->write(Protocol::OFFICIAL_BRANCHES_UPDATED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to update official branches" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_REPO_VERIFICATION, payload)) {
                    RepoVerificationEntry entry;
                    if (RepoVerificationEntry::fromIpcPayload(payload, entry) &&
                        RepoVerificationManager::saveVerification(entry)) {
                        clientSocket->write(Protocol::REPO_VERIFICATION_SAVED + Protocol::SEP);
                    } else {
                        clientSocket->write(Protocol::ERROR + "Failed to update repo verification" + Protocol::SEP);
                    }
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
                    const TransactionPayload decoded = TransactionPkg::parsePayload(payload);
                    helperUtils->setOperationCancelled(false);
                    helperUtils->processTransaction(clientSocket, taskPtr, decoded.items,
                                                    decoded.hasGlobalSbEnv, decoded.globalSbEnvOverride);
                } else if (Protocol::matchPrefix(raw, Protocol::SET_ADMIN_CONFIG, payload)) {
                    if (AdminConfigManager::savePayload(QString::fromUtf8(payload).trimmed()))
                        clientSocket->write(Protocol::ADMIN_CONFIG_SAVED + Protocol::SEP);
                    else
                        clientSocket->write(Protocol::ERROR + "Failed to save admin config" + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::RESOLVE_NEW_CONFIG, payload)) {
                    if (!NewConfigManager::applyResolvePayload(payload))
                        clientSocket->write(Protocol::ERROR + "Failed to update conf files" + Protocol::SEP);
                    clientSocket->write(Protocol::RESOLVE_NEW_CONFIG_DONE + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::READ_CONFIG_FILES, payload)) {
                    if (QByteArray resp; NewConfigManager::readConfigPairPayload(payload, resp))
                        clientSocket->write(Protocol::ROOT_CONFIG_DATA + resp + Protocol::SEP);
                } else if (Protocol::matchPrefix(raw, Protocol::INPUT, payload)) {
                    taskPtr->sendInput(payload);
                }
                if (clientSocket)
                    clientSocket->write(Protocol::LOG + "Process completed successfully" + Protocol::SEP);
            }
        });

        connect(clientSocket, &QLocalSocket::disconnected, qApp, [this] {
            if (clientSocket) {
                clientSocket->deleteLater();
                clientSocket = nullptr;
            }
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
