/**
 * @file RepoUtils.cpp
 * @brief Implementation of static internal package and repository utility functions.
 */

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QTextStream>

#include <array>

#include <RepoUtils.hpp>
#include <SlackwareUtils.hpp>

namespace RepoUtils {
    /**
     * @brief Returns the machine architecture as used in mirror paths.
     * @return "x86_64", "x86", or an empty QString when undetermined.
     */
    QString detectArch() {
        const QString arch = QSysInfo::buildCpuArchitecture();
        return (arch == u"i686" || arch == u"i586" || arch == u"i486" || arch == u"i386")
                   ? QStringLiteral("x86")
                   : arch;
    }

    /**
     * @brief Collapses runs of consecutive spaces into a single space and drops leading whitespace.
     * @param raw View over the raw text to normalize.
     * @return A newly built string with normalized internal whitespace.
     */
    QString normalizeSpaces(QStringView raw) {
        while (raw.startsWith(u' '))
            raw = raw.mid(1);

        QString normalized;
        normalized.reserve(raw.size());
        bool lastWasSpace = false;

        for (const QChar ch: raw) {
            if (ch == u' ') {
                if (!lastWasSpace) {
                    normalized.append(ch);
                    lastWasSpace = true;
                }
            } else {
                normalized.append(ch);
                lastWasSpace = false;
            }
        }

        return normalized;
    }

    /**
     * @brief Parses a boolean string representation commonly found in configuration files.
     * @param value Text view containing "true", "1", "false", "0", etc.
     * @param defaultValue Fallback value if undetermined.
     * @return Resolved boolean value.
     */
    bool parseBool(const QStringView value, const bool defaultValue) {
        const QString trimmed = value.trimmed().toString();
        if (trimmed.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0 ||
            trimmed == QLatin1String("1") ||
            trimmed.compare(QLatin1String("yes"), Qt::CaseInsensitive) == 0) {
            return true;
        }
        if (trimmed.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0 ||
            trimmed == QLatin1String("0") ||
            trimmed.compare(QLatin1String("no"), Qt::CaseInsensitive) == 0) {
            return false;
        }
        return defaultValue;
    }

    /**
     * @brief Checks if a given filename matches standard Slackware package archive extensions.
     * @param fileName File name or path view to inspect.
     * @return True if ending in .txz, .tgz, .tbz, or .tlz.
     */
    bool isPackageArchive(const QStringView fileName) {
        return fileName.endsWith(u".txz") || fileName.endsWith(u".tgz") ||
               fileName.endsWith(u".tbz") || fileName.endsWith(u".tlz");
    }

    /**
     * @brief Appends and extracts description metadata from a Slackware description line.
     * @param rawLine Raw text line from the package manifest or installed log.
     * @param prefix Package prefix (e.g., "packagename:").
     * @param outShortDesc Reference to the short summary description to populate.
     * @param outDetailedDesc Reference to the multi-line detailed description buffer.
     */
    void appendPkgDesc(QStringView rawLine, const QStringView prefix,
                       QString &outShortDesc, QString &outDetailedDesc) {
        while (rawLine.endsWith(u'\n') || rawLine.endsWith(u'\r'))
            rawLine = rawLine.chopped(1);

        QStringView content = rawLine;
        content = content.mid(prefix.length());

        const QString contentStr = normalizeSpaces(content);
        const QString trimmed = contentStr.trimmed();

        if (outShortDesc.isEmpty() && !trimmed.isEmpty()) {
            const int openParen = static_cast<int>(trimmed.indexOf(u'('));
            const int closeParen = static_cast<int>(trimmed.lastIndexOf(u')'));
            if (openParen != -1 && closeParen > openParen)
                outShortDesc = trimmed.mid(openParen + 1, closeParen - openParen - 1);
            else
                outShortDesc = trimmed;
        }

        if (!contentStr.isEmpty()) {
            outDetailedDesc += contentStr + u'\n';
        } else if (!outDetailedDesc.isEmpty() && !outDetailedDesc.endsWith(u"\n\n")) {
            outDetailedDesc += u'\n';
        }
    }

    /**
     * @brief Atomically writes @p lines to @p path using QSaveFile.
     * @param path Destination filesystem path.
     * @param lines Content lines to write.
     * @return True on success.
     */
    bool writeLines(const QString &path, const QStringList &lines) {
        QSaveFile sf(path);

        if (!sf.open(QIODevice::WriteOnly | QIODevice::Text))
            return false;

        QTextStream out(&sf);
        out << lines.join(u'\n') << u'\n';

        return sf.commit();
    }

    /**
     * @brief Searches for all ChangeLog.txt files within the binary and SlackBuild database directories.
     * @return A QStringList containing the absolute paths to all found ChangeLog files.
     */
    QStringList fetchChangeLogs() {
        QStringList foundFiles;

        for (const QString &dbRoot: {KLASS_DATABASE, KLASS_SLACKBUILDS_DB}) {
            const QDir rootDir(dbRoot);
            if (!rootDir.exists())
                continue;

            for (const QString &repo: rootDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                if (const QString path = dbRoot + repo + QStringLiteral("/ChangeLog.txt");
                    QFileInfo::exists(path)) {
                    foundFiles << path;
                }
            }
        }

        return foundFiles;
    }

    /**
     * @brief Locates a section header index in @p lines (case-insensitive, trimmed).
     * @param lines Configuration file lines.
     * @param sectionHeader Target section header string.
     * @return Zero-based index if found, or -1 otherwise.
     */
    int findSectionHeader(const QStringList &lines, const QString &sectionHeader) {
        for (int i = 0; i < lines.size(); ++i) {
            if (lines.at(i).trimmed().compare(sectionHeader, Qt::CaseInsensitive) == 0)
                return i;
        }
        return -1;
    }

    /**
     * @brief Guarantees that @p sectionHeader exists in @p lines, inserting it cleanly if absent.
     * @param lines Configuration file lines to inspect and update in place.
     * @param sectionHeader Target section header string.
     * @return Index of @p sectionHeader inside @p lines.
     */
    int ensureSectionHeader(QStringList &lines, const QString &sectionHeader) {
        if (const int idx = findSectionHeader(lines, sectionHeader); idx != -1)
            return idx;

        const int adminIdx = sectionHeader.compare(ADMIN_HEADER, Qt::CaseInsensitive) != 0
                                 ? findSectionHeader(lines, ADMIN_HEADER)
                                 : -1;

        if (adminIdx != -1) {
            int insertPos = adminIdx;
            if (insertPos > 0 && !lines.at(insertPos - 1).trimmed().isEmpty()) {
                lines.insert(insertPos, EMPTY);
                ++insertPos;
            }
            lines.insert(insertPos, sectionHeader);
            lines.insert(insertPos + 1, EMPTY);
            return insertPos;
        }

        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
            lines.append(EMPTY);
        lines.append(sectionHeader);
        return static_cast<int>(lines.size()) - 1;
    }

    /**
     * @brief Ensures all standard configuration headers exist in @p lines.
     * @param lines Configuration file lines to normalize in place.
     */
    void ensureAllHeaders(QStringList &lines) {
        constexpr std::array headers = {
            &OFFICIAL_HEADER,
            &THIRD_HEADER,
            &SLACKBUILD_HEADER,
            &VERIFICATION_HEADER,
            &EXCEPTION_HEADER,
            &PRIORITY_HEADER,
            &ADMIN_HEADER
        };

        for (const QString *header: headers)
            ensureSectionHeader(lines, *header);
    }

    /**
     * @brief Inserts @p newLine directly under @p sectionHeader, creating the header if missing.
     * @param lines Configuration file lines to update in place.
     * @param sectionHeader Target section header string.
     * @param newLine Configuration line to insert.
     */
    void insertUnderSection(QStringList &lines, const QString &sectionHeader, const QString &newLine) {
        const int idx = ensureSectionHeader(lines, sectionHeader);
        lines.insert(idx + 1, newLine);
    }

    /**
     * @brief Reads the configuration file. Creates it with standard headers if it does not exist.
     * @return QStringList containing the lines of the configuration file.
     */
    QStringList readConf() {
        QFile f(CONFIG_PATH);

        if (!f.exists()) {
            QStringList defaultTemplate = {
                OFFICIAL_HEADER, EMPTY,
                THIRD_HEADER, EMPTY,
                SLACKBUILD_HEADER, EMPTY,
                VERIFICATION_HEADER, EMPTY,
                EXCEPTION_HEADER, EMPTY,
                PRIORITY_HEADER, EMPTY,
                ADMIN_HEADER,
            };

            if (writeConf(defaultTemplate))
                return defaultTemplate;
            return {};
        }

        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return {};

        QStringList lines;
        QTextStream in(&f);

        while (!in.atEnd())
            lines << in.readLine();
        return lines;
    }

    /**
     * @brief Writes the provided list of lines to the repository configuration file, ensuring all section headers exist.
     * @param lines A QStringList containing the lines to be saved to the file.
     * @return True if the file was written successfully, false otherwise.
     */
    bool writeConf(const QStringList &lines) {
        (void) QDir().mkpath(QFileInfo(CONFIG_PATH).path());
        QStringList normalized = lines;
        ensureAllHeaders(normalized);
        return writeLines(CONFIG_PATH, normalized);
    }

    /**
     * @brief Retrieves the trimmed value of a configuration line beginning with a specific key prefix.
     * @param keyPrefix Prefix identifying the target key (e.g. "OFFICIAL_MIRROR=").
     * @return Value substring or empty string if not found.
     */
    QString readConfigValue(const QString &keyPrefix) {
        for (const QString &line: readConf()) {
            if (const QString trimmed = line.trimmed(); trimmed.startsWith(keyPrefix))
                return trimmed.mid(keyPrefix.length()).trimmed();
        }
        return {};
    }

    /**
     * @brief Updates an existing configuration line or inserts it under the designated section header.
     * @param sectionHeader Header line where new entries should be anchored (e.g. OFFICIAL_HEADER).
     * @param keyPrefix Key prefix identifying an existing entry to replace.
     * @param newLine Full replacement or new configuration line to write.
     * @return True if committed successfully.
     */
    bool setConfigValue(const QString &sectionHeader, const QString &keyPrefix, const QString &newLine) {
        QStringList lines = readConf();
        bool updated = false;

        for (QString &line: lines) {
            if (line.trimmed().startsWith(keyPrefix)) {
                line = newLine;
                updated = true;
                break;
            }
        }

        if (!updated)
            insertUnderSection(lines, sectionHeader, newLine);

        return writeConf(lines);
    }

    /**
     * @brief Removes any configuration line starting with the given prefix.
     * @param keyPrefix Prefix identifying entries to delete.
     * @return True on success.
     */
    bool removeConfigValue(const QString &keyPrefix) {
        const QStringList lines = readConf();
        QStringList updated;
        bool removed = false;

        for (const QString &line: lines) {
            if (line.trimmed().startsWith(keyPrefix)) {
                removed = true;
                continue;
            }
            updated.append(line);
        }

        return removed ? writeConf(updated) : true;
    }

    /**
     * @brief Removes exact matching configuration lines.
     * @param targets Set of exact trimmed line strings to remove.
     * @return True on success.
     */
    bool removeConfigLines(const QSet<QString> &targets) {
        const QStringList currentLines = readConf();
        QStringList updatedLines;
        updatedLines.reserve(currentLines.size());

        for (const QString &line: currentLines) {
            if (!targets.contains(line.trimmed()))
                updatedLines.append(line);
        }

        return writeConf(updatedLines);
    }

    /**
     * @brief Appends a configuration line under the specified section header if not already present.
     * @param sectionHeader Section header to place the line under.
     * @param newLine The configuration line to append.
     * @return True on success.
     */
    bool appendConfigLine(const QString &sectionHeader, const QString &newLine) {
        QStringList lines = readConf();
        for (const QString &line: lines) {
            if (line.trimmed() == newLine)
                return true;
        }

        insertUnderSection(lines, sectionHeader, newLine);
        return writeConf(lines);
    }

    /**
     * @brief Replaces an exact existing configuration line with a new line.
     * @param oldLine Exact line currently in configuration.
     * @param newLine New line to substitute.
     * @return True on success or if old line was absent.
     */
    bool replaceConfigLine(const QString &oldLine, const QString &newLine) {
        QStringList lines = readConf();
        bool found = false;

        for (QString &line: lines) {
            if (line.trimmed() == oldLine) {
                line = newLine;
                found = true;
                break;
            }
        }

        return found ? writeConf(lines) : true;
    }

    /**
     * @brief Replaces all content under a given section header until the next header or EOF.
     * @param sectionHeader Target section header identifier.
     * @param newSectionLines Sequence of lines to place inside the section.
     * @return True on success.
     */
    bool replaceConfigSection(const QString &sectionHeader, const QStringList &newSectionLines) {
        QStringList lines = readConf();
        const int sectionStart = findSectionHeader(lines, sectionHeader);
        int sectionEnd = static_cast<int>(lines.size());

        if (sectionStart != -1) {
            for (int j = sectionStart + 1; j < lines.size(); ++j) {
                if (lines.at(j).trimmed().startsWith(u'#')) {
                    sectionEnd = j;
                    break;
                }
            }
            lines.remove(sectionStart, sectionEnd - sectionStart);
        }

        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
            lines.append(EMPTY);

        QStringList block;
        block << sectionHeader;
        block.append(newSectionLines);
        block << EMPTY;

        lines.append(block);
        return writeConf(lines);
    }
}
