/**
 * @file NewConfigManager.hpp
 * @brief Header for scanning, resolving, and serializing Slackware .new configuration files.
 */

#ifndef NEWCONFIGMANAGER_HPP
#define NEWCONFIGMANAGER_HPP

#include <QByteArray>
#include <QList>
#include <QString>

/**
 * @enum NewConfigAction
 * @brief Action to be executed on a discovered .new configuration file.
 */
enum class NewConfigAction {
    Keep,
    Overwrite,
    Remove
};

/**
 * @struct NewConfigFileItem
 * @brief Structure containing metadata and targeted action for a .new file.
 */
struct NewConfigFileItem {
    QString newFilePath{};
    QString originalFilePath{};
    NewConfigAction action{NewConfigAction::Keep};
};

/**
 * @namespace NewConfigManager
 * @brief Filesystem and IPC utility functions for Slackware system configuration updates.
 */
namespace NewConfigManager {
    QList<NewConfigFileItem> scanNewFiles(const QString &rootDir = QStringLiteral("/etc"));

    [[nodiscard]] QString serializeResolvePayload(const QList<NewConfigFileItem> &items, bool backupOriginal);

    bool applyResolvePayload(const QByteArray &payload);

    /**
     * @brief Serializes a READ_CONFIG_FILES request pair.
     * @param oldPath Existing configuration file path.
     * @param newPath Incoming .new configuration file path.
     * @return UTF-8 encoded IPC request payload.
     */
    [[nodiscard]] inline QByteArray serializeReadRequest(const QString &oldPath, const QString &newPath) {
        return (oldPath + u'|' + newPath).toUtf8();
    }

    bool readConfigPairPayload(const QByteArray &payload, QByteArray &outResponse);

    bool parseRootConfigResponse(const QByteArray &payload, QString &outOldText, QString &outNewText,
                                 QString &outOldPath, QString &outNewPath);
}

#endif
