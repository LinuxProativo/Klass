/**
 * @file NewConfigWorker.cpp
 * @brief Implementation of the asynchronous diff computation worker.
 */

#include <QFile>

#include <Debug.hpp>
#include <NewConfigWorker.hpp>

/**
 * @brief Constructs the NewConfigWorker instance.
 * @param latestRequestId Shared atomic token used to skip obsolete queued requests immediately.
 * @param parent Optional parent QObject.
 */
NewConfigWorker::NewConfigWorker(std::shared_ptr<std::atomic<quint64> > latestRequestId, QObject *parent)
    : QObject(parent), m_latestRequestId(std::move(latestRequestId)) {}

/**
 * @brief Safely reads file content from disk and identifies permission issues.
 * @param path Absolute filesystem path to the target file.
 * @param denied Output boolean reference set to true if read fails due to permission errors.
 * @return Entire text content of the file, or an empty string if reading fails.
 */
QString NewConfigWorker::readFileSafe(const QString &path, bool &denied) {
    if (path.isEmpty())
        return {};

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        Debug::msg("Error to open file: " + file.errorString() + ". Code: " + QString::number(file.error()),
                   "NewConfigWorker", {DColor::LightRed});

        if (file.error() == QFileDevice::PermissionsError || file.error() == QFileDevice::OpenError)
            denied = true;

        return {};
    }

    QTextStream in(&file);
    return in.readAll();
}

/**
 * @brief Reads file contents from disk, detects permission errors, and computes line diff.
 * @param requestId Monotonic request identifier used to discard outdated queries.
 * @param oldPath Absolute path to the existing configuration file.
 * @param newPath Absolute path to the incoming .new configuration file.
 */
void NewConfigWorker::processDiff(const quint64 requestId, const QString &oldPath, const QString &newPath) {
    auto isStale = [this, requestId] {
        return m_latestRequestId && requestId != m_latestRequestId->load(std::memory_order_relaxed);
    };

    if (isStale())
        return;

    bool permissionDenied = false;

    const bool oldExists = QFile::exists(oldPath);
    const QString oldContent = readFileSafe(oldPath, permissionDenied);
    if (isStale())
        return;

    const QString newContent = readFileSafe(newPath, permissionDenied);
    if (isStale())
        return;

    QList<DiffEngine::DiffLine> diff;
    if (!permissionDenied) {
        if (oldExists) {
            diff = DiffEngine::computeDiff(oldContent, newContent);
        } else {
            diff = DiffEngine::computeDiff(QString{}, newContent);
        }
    }

    if (isStale())
        return;

    emit diffFinished(requestId, oldPath, newPath, diff, oldExists, permissionDenied);
}
