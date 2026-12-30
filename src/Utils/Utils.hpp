/**
 * @file Utils.hpp
 * @brief Header for general network utilities, high-performance gzip decompression, and helper functions.
 */

#ifndef UTILS_HPP
#define UTILS_HPP

#include <QByteArray>
#include <QNetworkReply>

#include <functional>

// Declaração de Estrutura
struct PendingPkg;

/**
 * @struct DownloadResult
 * @brief Represents the result status, HTTP response metadata, and payload of a download operation.
 */
struct DownloadResult {
    bool success{false};
    int statusCode{0};
    QByteArray data{};
    QString computedMd5{};
    QString errorString{};
    QNetworkReply::NetworkError error{QNetworkReply::NoError};
};

/**
 * @namespace Utils
 * @brief Utility class providing static network, decompression, and application helper methods.
 */
namespace Utils {
    DownloadResult download(const QUrl &url, const QString &destinationPath = {},
                            const QByteArray &range = {}, const std::function<bool()> &cancelCheck = nullptr,
                            QNetworkAccessManager *sharedNam = nullptr);

    bool isNetworkError(QNetworkReply::NetworkError error);

    QByteArray decompressGzip(const QString &filePath);

    void setAutostart(bool enable);

    QString extractBuildTag(QStringView version);

    QString serializePendingList(const QList<PendingPkg> &list);

    void releaseFreeMemory();
}

#endif
