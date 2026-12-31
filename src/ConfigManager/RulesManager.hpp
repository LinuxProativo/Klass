/**
 * @file RulesManager.hpp
 * @brief Header for managing priority and exception rules.
 */

#ifndef RULESMANAGER_HPP
#define RULESMANAGER_HPP

#include <QList>
#include <QRegularExpression>

#include <Packages.hpp>

inline const auto EXCEPT = QStringLiteral("exception");
inline const auto PRIORITY = QStringLiteral("priority");
inline const auto BY_CAT = QStringLiteral("category");
inline const auto BY_PKG = QStringLiteral("package");
inline const QRegularExpression RULE_REGEX(R"(^RULES\['(exception|priority)'\]=\(([^,]*),([^,]*),(.*)\)$)");

/**
 * @struct RuleEntry
 * @brief Represents a single exception or priority rule entry.
 */
struct RuleEntry {
    QString type{};
    QString repo{};
    QString scope{};
    QString rule{};

    /**
     * @brief Converts entry to formatted configuration line.
     */
    [[nodiscard]] QString toConfigLine() const {
        return QStringLiteral("RULES['%1']=(%2,%3,%4)").arg(type, repo, scope, rule);
    }

    /**
     * @brief Converts entry to a comma-delimited IPC string.
     */
    [[nodiscard]] QString toIpcString() const {
        return QStringLiteral("%1,%2,%3,%4").arg(type, repo, scope, rule);
    }

    [[nodiscard]] static QByteArray serializeList(const QList<RuleEntry> &rules);

    [[nodiscard]] static QList<RuleEntry> parseList(const QByteArray &bytes);

    [[nodiscard]] static bool matchesPackageExact(const QString &rulePattern, const QString &pkgName);
};

/**
 * @struct CompiledRule
 * @brief Internal structure for RulesManager to pre-compile Regexes and speed up resolution.
 */
struct CompiledRule {
    RuleEntry entry;
    QRegularExpression regex;
    bool isPackageScope{false};
    bool isAllRepo{false};
    bool isOfficialRepo{false};
    bool isRegexValid{false};
};

/**
 * @enum RuleSt
 * @brief The resolved outcome of applying exception/priority rules to one specific package instance.
 */
enum class RuleSt {
    Normal,
    Excluded,
    Prioritized
};

/**
 * @struct PkgKey
 * @brief Composite key used for hash map lookups.
 */
struct PkgKey {
    QString name;
    QString version;
    QString repo;

    bool operator==(const PkgKey &other) const {
        return name == other.name && version == other.version && repo == other.repo;
    }
};

/**
 * @brief Generates a hash value for a PkgKey object.
 * @param key PkgKey instance containing name, version, and repo.
 * @param seed Optional seed value.
 * @return Hash value.
 */
inline size_t qHash(const PkgKey &key, const size_t seed = 0) {
    return qHashMulti(seed, key.name, key.version, key.repo);
}

/**
 * @class RulesManager
 * @brief Handles reading, writing, and parsing rules in /etc/klass/klass.conf.
 */
class RulesManager {
public:
    static QList<RuleEntry> loadRules();

    static bool applyRules(const QList<RuleEntry> &toRemove, const QList<RuleEntry> &toAdd);

    static bool addRule(const RuleEntry &rule);

    static bool removeRules(const QList<RuleEntry> &rules);

    static bool editRule(const RuleEntry &oldRule, const RuleEntry &newRule);

    static QHash<PkgKey, RuleSt> resolveStatuses(const QList<const PkgInfo *> &allPkgs, const QList<RuleEntry> &r,
                                                 const QList<const SlackBuildInfo *> &allSlackBuilds = {});

private:
    static bool matchesCompiledRule(const CompiledRule &cRule, const QString &pkg, const QString &ver,
                                    const QString &cat, const QString &repo);
};

#endif
