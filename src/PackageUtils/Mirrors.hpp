/**
 * @file Mirrors.hpp
 * @brief Header for managing mirrors and repository configurations.
 */

#ifndef MIRRORS_HPP
#define MIRRORS_HPP

#include <functional>

#include <QByteArray>
#include <QList>
#include <QString>

#include <RepoUtils.hpp>

/**
 * @namespace Mirrors
 * @brief Manages repository mirror lists, SlackBuild repositories, and configuration parsing.
 */
namespace Mirrors {
    /**
     * @struct OfficialBranches
     * @brief Represents the activation status of secondary official Slackware branches.
     */
    struct OfficialBranches {
        bool pasture{false};
        bool testing{false};
        bool extra{false};

        [[nodiscard]] QByteArray toIpcPayload() const;

        [[nodiscard]] static OfficialBranches fromIpcPayload(const QByteArray &payload);
    };

    /**
     * @enum Channel
     * @brief Represents the release channel of the distribution.
     */
    enum class Channel {
        Stable,
        Current,
        Unknown
    };

    /**
     * @struct MirrorEntry
     * @brief Represents a package repository mirror server.
     */
    struct MirrorEntry {
        QString url{};
        QString country{};
    };

    /**
     * @struct MirrorPlusEntry
     * @brief Represents a third-party or supplementary repository mirror.
     */
    struct MirrorPlusEntry {
        QString name{};
        QString url{};

        /**
         * @brief Formats this third-party repository entry for IPC transmission.
         * @return String formatted as "name=url".
         */
        [[nodiscard]] QString toIpcString() const { return name + u'=' + url; }

        [[nodiscard]] static QByteArray serializeList(const QList<MirrorPlusEntry> &entries);

        [[nodiscard]] static QList<MirrorPlusEntry> parseList(const QByteArray &payload);
    };

    /**
     * @struct SlackBuildRepoEntry
     * @brief Represents a configured SlackBuild repository with an optional build tag.
     */
    struct SlackBuildRepoEntry {
        QString name{};
        QString url{};
        QString tag{};

        /**
         * @brief Formats this SlackBuild repository entry for IPC transmission.
         * @return String formatted as "name=url" or "name=url|tag".
         */
        [[nodiscard]] QString toIpcString() const {
            return tag.isEmpty() ? name + u'=' + url : name + u'=' + url + u'|' + tag;
        }

        [[nodiscard]] static QByteArray serializeList(const QList<SlackBuildRepoEntry> &entries);

        [[nodiscard]] static QList<SlackBuildRepoEntry> parseList(const QByteArray &payload);
    };

    QList<MirrorEntry> listAll();

    MirrorEntry activeOne();

    /**
     * @brief Sets the active official mirror URL in klass.conf.
     * @param url Full mirror URL including trailing slash.
     * @return True on success, false on I/O error.
     */
    inline bool setActive(const QString &url) {
        return RepoUtils::setConfigValue(OFFICIAL_HEADER, QStringLiteral("OFFICIAL_MIRROR="),
                                         QStringLiteral("OFFICIAL_MIRROR=") + url);
    }

    /**
     * @brief Returns the active official SlackBuild repository URL from klass.conf.
     * @return Configured SlackBuild URL, or empty if unset.
     */
    inline QString activeSlackBuild() {
        return RepoUtils::readConfigValue(QStringLiteral("SLACKBUILD_MIRROR="));
    }

    bool setActiveSlackBuild(const QString &url);

    QList<SlackBuildRepoEntry> listActiveSlackBuilds();

    bool enableSlackBuild(const SlackBuildRepoEntry &entry);

    bool disableSlackBuild(const QString &name);

    QList<MirrorPlusEntry> catalogue();

    QList<MirrorPlusEntry> listActive();

    bool enable(const MirrorPlusEntry &entry);

    bool disable(const QString &name);

    bool isUpdateRequired(const std::function<bool()> &cancelCheck = nullptr);

    OfficialBranches loadOfficialBranches();

    bool setOfficialBranches(const OfficialBranches &branches);

    Channel detectChannel();

    bool parseMirrorLine(const QString &raw, QString &outUrl);

    bool accept(const QString &url);

    QString extractTimestamp(const QString &text);
}

#endif
