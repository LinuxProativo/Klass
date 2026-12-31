/**
 * @file AdminConfigManager.cpp
 * @brief Implementation of AdminConfigManager for persistent settings in /etc/klass/klass.conf.
 */

#include <AdminConfigManager.hpp>
#include <RepoUtils.hpp>

/**
 * @brief Constructs an AdminConfigManager instance and loads existing settings.
 */
AdminConfigManager::AdminConfigManager() {
    postInstallTasks[PostInstallTask::UpdateMimeDatabase] = false;
    postInstallTasks[PostInstallTask::UpdateManDb] = true;
    postInstallTasks[PostInstallTask::UpdateDesktopDatabase] = false;
    postInstallTasks[PostInstallTask::UpdateGtkIconCache] = false;
    postInstallTasks[PostInstallTask::UpdateGrub] = false;
    postInstallTasks[PostInstallTask::UpdateLilo] = false;
    postInstallTasks[PostInstallTask::UpdateElilo] = false;
    postInstallTasks[PostInstallTask::GenerateInitrd] = false;
    postInstallTasks[PostInstallTask::ReinstallVBoxModules] = false;

    load();
}

/**
 * @brief Maps a post-installation task enum value to its configuration key string.
 * @param task The task enumeration value.
 * @return The corresponding configuration key name.
 */
QString AdminConfigManager::taskToKey(const PostInstallTask task) {
    switch (task) {
        case PostInstallTask::UpdateMimeDatabase:
            return QStringLiteral("TASK_UPDATE_MIME_DATABASE");
        case PostInstallTask::UpdateManDb:
            return QStringLiteral("TASK_UPDATE_MANDB");
        case PostInstallTask::UpdateDesktopDatabase:
            return QStringLiteral("TASK_UPDATE_DESKTOP_DATABASE");
        case PostInstallTask::UpdateGtkIconCache:
            return QStringLiteral("TASK_UPDATE_GTK_ICON_CACHE");
        case PostInstallTask::UpdateGrub:
            return QStringLiteral("TASK_UPDATE_GRUB");
        case PostInstallTask::UpdateLilo:
            return QStringLiteral("TASK_UPDATE_LILO");
        case PostInstallTask::UpdateElilo:
            return QStringLiteral("TASK_UPDATE_ELILO");
        case PostInstallTask::GenerateInitrd:
            return QStringLiteral("TASK_GENERATE_INITRD");
        case PostInstallTask::ReinstallVBoxModules:
            return QStringLiteral("TASK_REINSTALL_VBOX_MODULES");
    }
    return {};
}

/**
 * @brief Reads administrative parameters from /etc/klass/klass.conf.
 */
void AdminConfigManager::load() {
    const QStringList lines = RepoUtils::readConf();
    bool inSection = false;

    for (const QString &line: lines) {
        const QString trimmed = line.trimmed();

        if (trimmed.startsWith(u'#')) {
            inSection = trimmed.compare(ADMIN_HEADER, Qt::CaseInsensitive) == 0;
            continue;
        }

        if (!inSection || trimmed.isEmpty())
            continue;

        const int eqIdx = static_cast<int>(trimmed.indexOf(u'='));
        if (eqIdx == -1)
            continue;

        const QString key = trimmed.left(eqIdx).trimmed().toUpper();
        const QString val = trimmed.mid(eqIdx + 1).trimmed();

        if (key == QStringLiteral("DOWNLOAD_COMMAND")) {
            downloadCmd = val;
        } else if (key == QStringLiteral("DOWNLOAD_EXTRA_PARAMS")) {
            downloadCmdParams = val;
        } else if (key == QStringLiteral("VERIFY_SIGNATURE")) {
            checkSignature = RepoUtils::parseBool(val, true);
        } else if (key == QStringLiteral("VERIFY_CHECKSUM")) {
            checkChecksum = RepoUtils::parseBool(val, true);
        } else if (key == QStringLiteral("PREFERRED_CHECKSUM")) {
            preferChecksum = val;
        } else if (key == QStringLiteral("KEEP_CACHE")) {
            keepCacheEnabled = RepoUtils::parseBool(val, false);
        } else if (key == QStringLiteral("SLACKBUILD_GLOBAL_ENV")) {
            sbGlobalEnv = val.isEmpty() ? QString{} : QString::fromUtf8(QByteArray::fromBase64(val.toLatin1()));
        } else {
            for (auto it = postInstallTasks.begin(); it != postInstallTasks.end(); ++it) {
                if (key == taskToKey(it.key())) {
                    it.value() = RepoUtils::parseBool(val, false);
                    break;
                }
            }
        }
    }
}

/**
 * @brief Serializes the current settings into a semicolon-delimited key-value string.
 * @return A serialized representation for IPC transmission to the helper.
 */
QString AdminConfigManager::serializePayload() const {
    QStringList items;

    items << QStringLiteral("DOWNLOAD_COMMAND=") + downloadCmd;
    items << QStringLiteral("DOWNLOAD_EXTRA_PARAMS=") + downloadCmdParams;
    items << QStringLiteral("VERIFY_SIGNATURE=") + (checkSignature ? QStringLiteral("true") : QStringLiteral("false"));
    items << QStringLiteral("VERIFY_CHECKSUM=") + (checkChecksum ? QStringLiteral("true") : QStringLiteral("false"));
    items << QStringLiteral("PREFERRED_CHECKSUM=") + preferChecksum;
    items << QStringLiteral("KEEP_CACHE=") + (keepCacheEnabled ? QStringLiteral("true") : QStringLiteral("false"));
    items << QStringLiteral("SLACKBUILD_GLOBAL_ENV=") + QString::fromLatin1(sbGlobalEnv.toUtf8().toBase64());
    for (auto it = postInstallTasks.cbegin(); it != postInstallTasks.cend(); ++it) {
        items << taskToKey(it.key()) + QStringLiteral("=") + (it.value()
                                                                  ? QStringLiteral("true")
                                                                  : QStringLiteral("false"));
    }
    return items.join(u';');
}

/**
 * @brief Writes the configuration block into /etc/klass/klass.conf preserving other sections.
 * @param payload The serialized key-value pairs to write.
 * @return True on successful write and commit, false otherwise.
 */
bool AdminConfigManager::savePayload(const QString &payload) {
    QStringList adminBlock;
    for (const QString &pair: payload.split(u';', Qt::SkipEmptyParts))
        adminBlock << pair.trimmed();

    return RepoUtils::replaceConfigSection(ADMIN_HEADER, adminBlock);
}
