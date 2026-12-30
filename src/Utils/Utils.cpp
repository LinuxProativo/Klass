/**
 * @file Utils.cpp
 * @brief Implementation of general utility helper functions and high-performance gzip decompression.
 */

#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QTimer>

#include <RepositoryTab.hpp>
#include <SlackwareUtils.hpp>
#include <Utils.hpp>

#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#if defined(__linux__) && defined(__GLIBC__)
#include <malloc.h>
#endif

namespace Utils {
    /**
     * @brief Synchronously downloads data from a specified URL.
     * @param url The target endpoint to fetch.
     * @param destinationPath Optional filesystem destination path to write streamed data directly.
     * @param range Optional HTTP Range header (e.g., "bytes=0-255").
     * @param cancelCheck Optional callback executed periodically to query whether to abort.
     * @param sharedNam Optional QNetworkAccessManager to reuse connections/TLS across multiple downloads.
     * @return DownloadResult Containing execution status, HTTP status code, on-the-fly MD5, error details, and payload.
     */
    DownloadResult download(const QUrl &url, const QString &destinationPath,
                            const QByteArray &range, const std::function<bool()> &cancelCheck,
                            QNetworkAccessManager *sharedNam) {
        DownloadResult result;
        QNetworkRequest request(url);
        request.setMaximumRedirectsAllowed(20);
        request.setHeader(QNetworkRequest::UserAgentHeader, "Wget/1.21.4");
        request.setRawHeader("Accept", "*/*");
        request.setRawHeader("Accept-Encoding", "identity");
        request.setRawHeader("Connection", "keep-alive");

        if (!range.isEmpty())
            request.setRawHeader("Range", range);

        const bool toFile = !destinationPath.isEmpty();
        const QString tempPath = destinationPath + QStringLiteral(".part");
        QFile file;
        QCryptographicHash md5(QCryptographicHash::Md5);
        QByteArray inMemoryBuffer;

        if (toFile) {
            const QFileInfo fileInfo(destinationPath);
            if (const QDir dir = fileInfo.dir(); !dir.exists())
                dir.mkpath(QStringLiteral("."));

            file.setFileName(tempPath);
            if (!file.open(QIODevice::WriteOnly)) {
                result.success = false;
                return result;
            }
        }

        QEventLoop loop;
        QNetworkAccessManager localNam;
        QNetworkAccessManager *nam = sharedNam ? sharedNam : &localNam;
        QNetworkReply *reply = nam->get(request);

        QObject::connect(reply, &QNetworkReply::readyRead, [&] {
            const QByteArray chunk = reply->readAll();
            if (chunk.isEmpty()) return;

            if (toFile) {
                file.write(chunk);
                md5.addData(chunk);
            } else {
                inMemoryBuffer.append(chunk);
            }
        });

        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);

        QTimer timer;
        if (cancelCheck) {
            QObject::connect(&timer, &QTimer::timeout, [&] {
                if (reply->isRunning() && cancelCheck()) {
                    reply->abort();
                    loop.quit();
                }
            });
            timer.start(100);
        }

        loop.exec();
        timer.stop();

        result.statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        result.error = reply->error();
        if (result.error != QNetworkReply::NoError)
            result.errorString = reply->errorString();

        if (toFile) {
            if (reply->bytesAvailable() > 0) {
                const QByteArray remaining = reply->readAll();
                file.write(remaining);
                md5.addData(remaining);
            }
            file.close();
        } else {
            if (reply->bytesAvailable() > 0)
                inMemoryBuffer.append(reply->readAll());
        }

        if (result.error == QNetworkReply::NoError && result.statusCode >= 200 && result.statusCode < 300) {
            result.success = true;
            if (toFile) {
                result.computedMd5 = QString::fromLatin1(md5.result().toHex());
                QFile::remove(destinationPath);
                if (!file.rename(destinationPath)) {
                    result.success = false;
                    QFile::remove(tempPath);
                }
            } else {
                result.data = inMemoryBuffer;
            }
        } else {
            result.success = false;
            if (toFile)
                QFile::remove(tempPath);
        }

        reply->deleteLater();
        return result;
    }

    /**
     * @brief Checks whether @p error indicates a network/connection failure rather than an HTTP/file error.
     * @param error Network error code returned by QNetworkReply.
     * @return True when retrying fallback URLs on the same connection is unlikely to succeed.
     */
    bool isNetworkError(const QNetworkReply::NetworkError error) {
        switch (error) {
            case QNetworkReply::ConnectionRefusedError:
            case QNetworkReply::RemoteHostClosedError:
            case QNetworkReply::HostNotFoundError:
            case QNetworkReply::TimeoutError:
            case QNetworkReply::TemporaryNetworkFailureError:
            case QNetworkReply::NetworkSessionFailedError:
            case QNetworkReply::BackgroundRequestNotAllowedError:
            case QNetworkReply::ProxyConnectionRefusedError:
            case QNetworkReply::ProxyConnectionClosedError:
            case QNetworkReply::ProxyNotFoundError:
            case QNetworkReply::ProxyTimeoutError:
            case QNetworkReply::UnknownNetworkError:
            case QNetworkReply::UnknownProxyError:
                return true;
            default:
                return false;
        }
    }

    /**
     * @brief Ultra-fast in-memory Gzip decompression using kernel mmap and raw zlib inflate.
     * @param filePath Absolute path to the .gz archive.
     * @return Decompressed raw byte payload inside a single contiguous QByteArray, or empty on failure.
     */
    QByteArray decompressGzip(const QString &filePath) {
        const QByteArray localPath = filePath.toLocal8Bit();
        const int fd = open(localPath.constData(), O_RDONLY);
        if (fd < 0)
            return {};

        struct stat st{};
        if (fstat(fd, &st) != 0 || st.st_size < 18) {
            close(fd);
            return {};
        }

        const auto fileSize = static_cast<size_t>(st.st_size);

        void *map = mmap(nullptr, fileSize, PROT_READ, MAP_SHARED, fd, 0);
        close(fd);

        if (map == MAP_FAILED)
            return {};

        madvise(map, fileSize, MADV_WILLNEED | MADV_SEQUENTIAL);

        const auto *srcBytes = static_cast<const uint8_t *>(map);

        if (srcBytes[0] != 0x1f || srcBytes[1] != 0x8b) {
            munmap(map, fileSize);
            return {};
        }

        uint32_t expectedSize = 0;
        std::memcpy(&expectedSize, srcBytes + fileSize - 4, sizeof(uint32_t));

        QByteArray output;
        if (expectedSize > 0 && expectedSize <= 512 * 1024 * 1024) {
            output.resize(expectedSize);
        } else {
            output.resize(static_cast<qsizetype>(fileSize) * 4);
        }

        z_stream strm{};
        strm.next_in = const_cast<Bytef *>(srcBytes);
        strm.avail_in = static_cast<uInt>(fileSize);

        if (inflateInit2(&strm, 16 + MAX_WBITS) != Z_OK) {
            munmap(map, fileSize);
            return {};
        }

        strm.next_out = reinterpret_cast<Bytef *>(output.data());
        strm.avail_out = static_cast<uInt>(output.size());

        int ret = inflate(&strm, Z_FINISH);

        if (ret == Z_STREAM_END) {
            output.resize(static_cast<qsizetype>(strm.total_out));
            inflateEnd(&strm);
            munmap(map, fileSize);
            return output;
        }

        while (ret == Z_OK || ret == Z_BUF_ERROR) {
            constexpr size_t CHUNK = 262144;
            const auto oldSize = static_cast<qsizetype>(strm.total_out);
            output.resize(oldSize + static_cast<qsizetype>(CHUNK));

            strm.next_out = reinterpret_cast<Bytef *>(output.data() + oldSize);
            strm.avail_out = static_cast<uInt>(CHUNK);

            ret = inflate(&strm, Z_FINISH);
        }

        output.resize(static_cast<qsizetype>(strm.total_out));
        inflateEnd(&strm);
        munmap(map, fileSize);

        return ret == Z_STREAM_END ? output : QByteArray{};
    }

    /**
     * @brief Enables or disables the XDG autostart entry for the application.
     * @param enable True to create the autostart entry, false to remove it.
     */
    void setAutostart(const bool enable) {
        const QDir autostartDir(AUTOSTART_CONFIG);

        if (!autostartDir.exists()) {
            if (!autostartDir.mkpath(QStringLiteral(".")))
                return;
        }

        const QString desktopFilePath = autostartDir.absoluteFilePath(DESKTOP_FILE);

        if (enable) {
            QFile file(desktopFilePath);
            if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
                return;

            QTextStream out(&file);
            out << "[Desktop Entry]\n"
                    << "Type=Application\n"
                    << "Name=Klass Package Manager\n"
                    << "Comment=Starts the Klass Package Manager in the background\n"
                    << "Exec=klass --autostart\n"
                    << "Icon=klass\n"
                    << "Terminal=false\n"
                    << "Categories=System;Utility;\n"
                    << "X-GNOME-Autostart-enabled=true\n"
                    << "X-KDE-autostart-after=panel\n";

            file.close();
            return;
        }

        if (QFile::exists(desktopFilePath))
            QFile::remove(desktopFilePath);
    }

    /**
     * @brief Extracts the Slackware build tag from a package version string.
     * @param version The version string view to inspect.
     * @return The extracted build tag or an empty string if none is found.
     */
    QString extractBuildTag(const QStringView version) {
        const int buildPos = static_cast<int>(version.lastIndexOf(u'-'));
        const QStringView build = buildPos >= 0 ? version.mid(buildPos + 1) : version;

        int tagPos = 0;
        while (tagPos < build.length() && build.at(tagPos).isDigit())
            ++tagPos;

        return tagPos < build.length() ? build.mid(tagPos).toString() : QString{};
    }

    /**
     * @brief Serializes a list of pending packages or SlackBuilds into a comma-delimited payload for helper execution.
     * @param list The list of pending items to serialize.
     * @return The formatted payload string.
     */
    QString serializePendingList(const QList<PendingPkg> &list) {
        QStringList formatted;
        formatted.reserve(list.size());
        for (const auto &p: list) {
            QString entry;
            entry.reserve(
                p.name.size() + p.version.size() + p.repoName.size() + p.category.size() + p.fullDownloadUrl.size() +
                p.ascUrl.size() + p.md5sum.size() + p.ascMd5sum.size() + p.sbBaseUrl.size() + p.sbLocation.size() +
                p.sbFiles.size() + p.sbTag.size() + 12);

            entry += p.name + u'|' + p.version + u'|' + p.repoName + u'|';
            entry += p.category + u'|' + p.fullDownloadUrl + u'|' + p.ascUrl + u'|';
            entry += p.md5sum + u'|' + p.ascMd5sum + u'|';
            entry += p.sbBaseUrl + u'|' + p.sbLocation + u'|' + p.sbFiles + u'|' + p.sbTag;

            formatted.append(std::move(entry));
        }
        return formatted.join(u',');
    }

    /**
     * @brief Forces the glibc allocator to release cached, unused heap memory back to the operating system kernel.
     */
    void releaseFreeMemory() {
#if defined(__linux__) && defined(__GLIBC__)
        malloc_trim(0);
#endif
    }
}
