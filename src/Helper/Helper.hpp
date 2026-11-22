/**
 * @file Helper.hpp
 * @brief Header for Helper Daemon.
 */

#ifndef HELPER_HPP
#define HELPER_HPP

#include <QList>
#include <QLocalServer>
#include <QObject>
#include <QStandardPaths>

#include <HelperUtils.hpp>

/**
 * @class Helper
 * @brief Root-level daemon responsible for managing privileged operations.
 */
class Helper final : public QObject {
    Q_OBJECT

public:
    explicit Helper(QObject *parent = nullptr);

    ~Helper() override;

private:
    static bool validateClient(const QLocalSocket *socket, bool &isInstaller);

    static bool isInstallerClient(qint64 pid);

    void removeClient(QLocalSocket *socket);

    QLocalServer *server{};
    QLocalSocket *mainClient{};
    QList<QLocalSocket *> clients{};
};

#endif
