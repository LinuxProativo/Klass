/**
 * @file RulesManager.cpp
 * @brief Implementation of RulesManager for parsing and serializing exception/priority rules.
 */

#include <RepoUtils.hpp>
#include <RulesManager.hpp>
#include <SlackwareUtils.hpp>

/**
 * @brief Checks if a package, version, repository, and category match a compiled rule.
 * @param cRule The compiled rule containing evaluation flags and regular expressions.
 * @param pkg The name of the package to be evaluated.
 * @param ver The version of the package.
 * @param cat The category or scope of the package.
 * @param repo The repository where the package originates.
 * @return True if the package details satisfy the rule criteria; otherwise false.
 */
bool RulesManager::matchesCompiledRule(const CompiledRule &cRule, const QString &pkg, const QString &ver,
                                       const QString &cat, const QString &repo) {
    const RuleEntry &rule = cRule.entry;

    if (!cRule.isAllRepo && !(cRule.isOfficialRepo && SlackUtils::isOfficialRepo(repo)) && !rule.repo.isEmpty() &&
        rule.repo != repo)
        return false;

    if (!cRule.isPackageScope) {
        if (cat.isEmpty())
            return false;

        if (cat.compare(rule.rule, Qt::CaseInsensitive) == 0)
            return true;

        return cRule.isRegexValid && cRule.regex.match(cat).hasMatch();
    }

    const QString fullPkgVersion = ver.isEmpty() ? pkg : QStringLiteral("%1-%2").arg(pkg, ver);

    if (rule.rule.compare(pkg, Qt::CaseInsensitive) == 0 ||
        rule.rule.compare(fullPkgVersion, Qt::CaseInsensitive) == 0) {
        return true;
    }

    if (cRule.isRegexValid) {
        if (cRule.regex.match(pkg).hasMatch() || cRule.regex.match(fullPkgVersion).hasMatch())
            return true;
    }

    return false;
}

/**
 * @brief Parses raw klass.conf lines into structured RuleEntry objects.
 * @return List of parsed RuleEntry items.
 */
QList<RuleEntry> RulesManager::loadRules() {
    const QStringList lines = RepoUtils::readConf();
    QList<RuleEntry> rules;

    for (const QString &line: lines) {
        if (const QRegularExpressionMatch match = RULE_REGEX.match(line.trimmed()); match.hasMatch()) {
            RuleEntry entry;
            entry.type = match.captured(1);
            entry.repo = match.captured(2);
            entry.scope = match.captured(3);
            entry.rule = match.captured(4);
            rules.append(entry);
        }
    }
    return rules;
}

/**
 * @brief Appends a single rule line under its section (# Exceptions or # Priorities).
 * @param rule RuleEntry to persist.
 * @return True on success.
 */
bool RulesManager::addRule(const RuleEntry &rule) {
    const QString targetLine = rule.toConfigLine();
    const QString header = (rule.type == EXCEPT) ? EXCEPTION_HEADER : PRIORITY_HEADER;
    return RepoUtils::appendConfigLine(header, targetLine);
}

/**
 * @brief Removes rule lines completely from klass.conf.
 * @param rules List of RuleEntry items to remove.
 * @return True on success.
 */
bool RulesManager::removeRules(const QList<RuleEntry> &rules) {
    QSet<QString> targets;
    targets.reserve(rules.size());
    for (const RuleEntry &r: rules)
        targets.insert(r.toConfigLine());

    return RepoUtils::removeConfigLines(targets);
}

/**
 * @brief Replaces an existing rule line with a new one in place.
 * @param oldRule The rule currently stored in klass.conf.
 * @param newRule The rule's new replacement values.
 * @return True on success.
 */
bool RulesManager::editRule(const RuleEntry &oldRule, const RuleEntry &newRule) {
    return RepoUtils::replaceConfigLine(oldRule.toConfigLine(), newRule.toConfigLine());
}

/**
 * @brief Resolves exception and priority rules across the cross-repository package and SlackBuild universe.
 *        Official update branches (Patches/Testing) always inherit base Slackware categories and rules
 *        even when repository tabs are not merged.
 * @param allPkgs List of pointers to package metadata across all loaded repositories.
 * @param r List of user-defined exception and priority rules.
 * @param allSlackBuilds List of pointers to SlackBuild metadata across all loaded SlackBuild repositories.
 * @return QHash mapping each composite package key to its resolved RuleSt status.
 */
QHash<PkgKey, RuleSt> RulesManager::resolveStatuses(const QList<const PkgInfo *> &allPkgs, const QList<RuleEntry> &r,
                                                    const QList<const SlackBuildInfo *> &allSlackBuilds) {
    if (r.isEmpty())
        return {};

    QHash<PkgKey, RuleSt> result;
    QList<CompiledRule> exceptionRules;
    QList<CompiledRule> priorityRules;

    for (const RuleEntry &rule: r) {
        CompiledRule cRule;
        cRule.entry = rule;
        cRule.isPackageScope = rule.scope == BY_PKG;
        cRule.isAllRepo = rule.repo == ALL_REPOSITORIES;
        cRule.isOfficialRepo = rule.repo == OFFICIAL_REPOSITORIES;
        cRule.regex = QRegularExpression(rule.rule, QRegularExpression::CaseInsensitiveOption);
        cRule.isRegexValid = cRule.regex.isValid() && !rule.rule.trimmed().isEmpty();

        if (rule.type == EXCEPT)
            exceptionRules.append(cRule);
        else if (rule.type == PRIORITY)
            priorityRules.append(cRule);
    }

    struct RuleTarget {
        QString name;
        QString version;
        QString altVersion;
        QString category;
        QString repoName;
    };

    QList<RuleTarget> targets;
    targets.reserve(allPkgs.size() + allSlackBuilds.size());

    QHash<QString, QString> officialCategories;
    officialCategories.reserve(allPkgs.size());

    for (const auto *pkg: allPkgs) {
        targets.append({pkg->name, pkg->version, {}, pkg->category, pkg->repoName});
        if (SlackUtils::isOfficialBase(pkg->repoName) && !pkg->category.isEmpty())
            officialCategories.insert(pkg->name, pkg->category);
    }

    for (const auto *sb: allSlackBuilds) {
        const QString displayVersion = (sb->isInstalled && !sb->installedVersion.isEmpty())
                                           ? sb->installedVersion
                                           : sb->version;
        const QString altVer = (sb->isInstalled && !sb->installedVersion.isEmpty() &&
                                sb->installedVersion != sb->version)
                                   ? sb->version
                                   : QString{};
        targets.append({sb->name, displayVersion, altVer, sb->category, sb->repoName});
    }

    auto matchesTarget = [&](const CompiledRule &cRule, const RuleTarget &t, const QString &cat,
                             const QString &repo) -> bool {
        if (matchesCompiledRule(cRule, t.name, t.version, cat, repo))
            return true;
        return !t.altVersion.isEmpty() && matchesCompiledRule(cRule, t.name, t.altVersion, cat, repo);
    };

    auto matchesException = [&](const CompiledRule &cRule, const RuleTarget &t) -> bool {
        if (matchesTarget(cRule, t, t.category, t.repoName))
            return true;

        if (!SlackUtils::isPatchesRepo(t.repoName) && !SlackUtils::isTestingRepo(t.repoName))
            return false;

        const QString effectiveCat = officialCategories.value(t.name, t.category);
        return matchesTarget(cRule, t, effectiveCat, SLACK_OFICIAL);
    };

    QSet<QString> excludedGlobalNames;
    for (const CompiledRule &cRule: exceptionRules) {
        if (!cRule.isPackageScope || !cRule.isAllRepo)
            continue;

        for (const auto &t: targets) {
            if (matchesException(cRule, t))
                excludedGlobalNames.insert(t.name);
        }
    }

    for (const auto &t: targets) {
        bool isExcluded = excludedGlobalNames.contains(t.name);

        if (!isExcluded) {
            for (const CompiledRule &cRule: exceptionRules) {
                if (matchesException(cRule, t)) {
                    isExcluded = true;
                    break;
                }
            }
        }

        if (isExcluded)
            result.insert({t.name, t.version, t.repoName}, RuleSt::Excluded);
    }

    if (priorityRules.isEmpty())
        return result;

    QHash<QString, QList<const RuleTarget *> > byName;
    byName.reserve(targets.size());
    for (const auto &t: targets)
        byName[t.name].append(&t);

    for (auto it = byName.constBegin(); it != byName.constEnd(); ++it) {
        const QList<const RuleTarget *> &instances = it.value();

        const RuleTarget *winner = nullptr;
        for (const auto *inst: instances) {
            for (const CompiledRule &cRule: priorityRules) {
                if (matchesTarget(cRule, *inst, inst->category, inst->repoName)) {
                    winner = inst;
                    break;
                }
            }
            if (winner) break;
        }

        if (!winner)
            continue;

        for (const auto *inst: instances) {
            if (inst->repoName != winner->repoName)
                result.insert({inst->name, inst->version, inst->repoName}, RuleSt::Excluded);
            else if (inst == winner)
                result.insert({inst->name, inst->version, inst->repoName}, RuleSt::Prioritized);
        }
    }

    return result;
}

/**
 * @brief Atomically removes @p toRemove and adds @p toAdd in a single klass.conf read/write pass.
 * @param toRemove List of RuleEntry items to remove.
 * @param toAdd List of RuleEntry items to append.
 * @return True on success.
 */
bool RulesManager::applyRules(const QList<RuleEntry> &toRemove, const QList<RuleEntry> &toAdd) {
    if (toRemove.isEmpty() && toAdd.isEmpty())
        return true;

    QSet<QString> removeTargets;
    removeTargets.reserve(toRemove.size());
    for (const RuleEntry &r: toRemove)
        removeTargets.insert(r.toConfigLine());

    const QStringList currentLines = RepoUtils::readConf();
    QStringList lines;
    lines.reserve(currentLines.size() + toAdd.size());

    bool modified = false;
    for (const QString &line: currentLines) {
        if (removeTargets.contains(line.trimmed())) {
            modified = true;
            continue;
        }
        lines.append(line);
    }

    QSet<QString> existing;
    existing.reserve(lines.size());
    for (const QString &line: lines)
        existing.insert(line.trimmed());

    for (const RuleEntry &rule: toAdd) {
        const QString targetLine = rule.toConfigLine();
        if (existing.contains(targetLine))
            continue;

        const QString header = rule.type == EXCEPT ? EXCEPTION_HEADER : PRIORITY_HEADER;
        RepoUtils::insertUnderSection(lines, header, targetLine);

        existing.insert(targetLine);
        modified = true;
    }

    return modified ? RepoUtils::writeConf(lines) : true;
}

/**
 * @brief Serializes a list of rule entries into a semicolon-delimited UTF-8 IPC payload.
 * @param rules List of RuleEntry items to serialize.
 * @return UTF-8 encoded payload bytes.
 */
QByteArray RuleEntry::serializeList(const QList<RuleEntry> &rules) {
    QStringList out;
    out.reserve(rules.size());
    for (const auto &r: rules)
        out.append(r.toIpcString());
    return out.join(u';').toUtf8();
}

/**
 * @brief Deserializes a semicolon-delimited UTF-8 IPC payload into a list of rule entries.
 * @param bytes Raw UTF-8 payload bytes.
 * @return Parsed list of RuleEntry items.
 */
QList<RuleEntry> RuleEntry::parseList(const QByteArray &bytes) {
    QList<RuleEntry> list;
    for (const QString &block: QString::fromUtf8(bytes).trimmed().split(u';', Qt::SkipEmptyParts)) {
        if (const QStringList parts = block.split(u','); parts.size() >= 4)
            list.append({parts[0], parts[1], parts[2], parts.mid(3).join(u',')});
    }
    return list;
}

/**
 * @brief Checks whether @p rulePattern targets only @p pkgName (either literal or ^escaped$ form, case-insensitive).
 * @param rulePattern Pattern stored in RuleEntry::rule.
 * @param pkgName Base package name to compare against.
 * @return True if @p rulePattern matches only @p pkgName.
 */
bool RuleEntry::matchesPackageExact(const QString &rulePattern, const QString &pkgName) {
    const QString exactRegex = QStringLiteral("^%1$").arg(QRegularExpression::escape(pkgName));
    return rulePattern.compare(pkgName, Qt::CaseInsensitive) == 0 ||
           rulePattern.compare(exactRegex, Qt::CaseInsensitive) == 0;
}
