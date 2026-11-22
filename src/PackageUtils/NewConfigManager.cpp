/**
 * @file NewConfigManager.cpp
 * @brief Implementation of filesystem scanning and file reading for .new configurations.
 */

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTextStream>

#include <NewConfigManager.hpp>

/**
 * @brief Scans a root directory recursively to find all files with a .new extension.
 * @param rootDir The root directory where searching begins (defaults to /etc).
 * @return A list of NewConfigFileItem structs representing each found .new file.
 */
QList<NewConfigFileItem> NewConfigManager::scanNewFiles(const QString &rootDir) {
    QList<NewConfigFileItem> results;

    QDirIterator it(rootDir, QStringList{QStringLiteral("*.new")}, QDir::Files,
                    QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);

    while (it.hasNext()) {
        it.next();
        const QString newPath = it.filePath();
        const QString origPath = newPath.chopped(4);

        results.append({newPath, origPath, QFile::exists(origPath), NewConfigAction::Keep});
    }

    return results;
}
