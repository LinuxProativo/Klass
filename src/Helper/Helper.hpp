/**
* @file Helper.hpp
 * @brief Header for Helper Daemon.
 */

#ifndef HELPER_HPP
#define HELPER_HPP

#include <QLocalServer>
#include <QLocalSocket>
#include <QObject>
#include <QPointer>

#include <HelperUtils.hpp>

/**
 * @class Helper
 * @brief Root-level daemon responsible for managing privileged operations for a single client.
 */
class Helper final : public QObject {
    Q_OBJECT

public:
    explicit Helper(QObject *parent = nullptr);

    ~Helper() override;

private:
    static bool validateClient(const QLocalSocket *socket);

    QLocalServer *server{};
    QPointer<QLocalSocket> clientSocket{};
    HelperUtils *helperUtils{};
};

#endif
