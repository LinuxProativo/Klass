/**
 * @file Utils.cpp
 * @brief Implementation of general utility helper functions.
 */

#include <QDir>
#include <QEventLoop>
#include <QFile>

#include <RepositoryTab.hpp>
#include <Utils.hpp>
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
     * @return DownloadResult Containing execution status, HTTP status code, on-the-fly MD5, and payload.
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
     * @brief Decompresses a targeted Gzip archive data stream directly into a memory buffer.
     * @param filePath The exact source target address pointing to the archived tracking manifest on disk.
     * @return The fully inflated plain text document string, or a null-initialized fallback container.
     */
    QString readGzipFile(const QString &filePath) {
        const auto file = gzopen(filePath.toLocal8Bit().constData(), "rb");
        if (!file)
            return {};

        QByteArray uncompressedData;
        char buffer[16384];
        int bytesRead = 0;

        if (const QFile f(filePath); f.exists())
            uncompressedData.reserve(static_cast<int>(f.size() * 5));

        while ((bytesRead = gzread(file, buffer, sizeof(buffer))) > 0)
            uncompressedData.append(buffer, bytesRead);

        gzclose(file);
        return QString::fromUtf8(uncompressedData);
    }

    /**
     * @brief Streams a Gzip-compressed text file line by line without loading the entire buffer into RAM.
     * @param filePath Path to the .gz file.
     * @param lineCallback Callback invoked per line; returning false aborts reading early.
     * @return True if the file was opened and streamed, false on open failure.
     */
    bool forEachGzipLine(const QString &filePath, const std::function<bool(const QString &)> &lineCallback) {
        const gzFile file = gzopen(filePath.toLocal8Bit().constData(), "rb");
        if (!file)
            return false;

        QByteArray leftover;
        char buffer[32768];
        int bytesRead = 0;
        bool keepGoing = true;

        while (keepGoing && (bytesRead = gzread(file, buffer, sizeof(buffer))) > 0) {
            qsizetype start = 0;
            for (qsizetype i = 0; i < bytesRead; ++i) {
                if (buffer[i] == '\n') {
                    QString line;
                    if (leftover.isEmpty()) {
                        line = QString::fromUtf8(buffer + start, i - start);
                    } else {
                        leftover.append(buffer + start, i - start);
                        line = QString::fromUtf8(leftover);
                        leftover.clear();
                    }
                    if (!lineCallback(line)) {
                        keepGoing = false;
                        break;
                    }
                    start = i + 1;
                }
            }
            if (keepGoing && start < bytesRead)
                leftover.append(buffer + start, bytesRead - start);
        }

        if (keepGoing && !leftover.isEmpty())
            lineCallback(QString::fromUtf8(leftover));

        gzclose(file);
        return true;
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
        const QStringView build = (buildPos >= 0) ? version.mid(buildPos + 1) : version;

        int tagPos = 0;
        while (tagPos < build.length() && build.at(tagPos).isDigit())
            ++tagPos;

        return tagPos < build.length() ? build.mid(tagPos).toString() : QString{};
    }

    /**
     * @brief Serializes a list of pending packages into a comma-delimited string payload for helper execution.
     * @param list The list of pending packages to serialize.
     * @return The formatted payload string.
     */
    QString serializePendingList(const QList<PendingPkg> &list) {
        QStringList formatted;
        formatted.reserve(list.size());
        for (const auto &p: list) {
            QString entry;
            entry.reserve(
                p.name.size() + p.version.size() + p.repoName.size() + p.category.size() + p.fullDownloadUrl.size()
                + p.ascUrl.size() + p.md5sum.size() + p.ascMd5sum.size() + 8);

            entry += p.name + u'|' + p.version + u'|' + p.repoName + u'|';
            entry += p.category + u'|' + p.fullDownloadUrl + u'|' + p.ascUrl + u'|';
            entry += p.md5sum + u'|' + p.ascMd5sum;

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
