#include "schema.hpp"

#include <map>
#include <set>

std::vector<std::string> check(const Settings& settings, const std::vector<Rule>& rules) {
    std::map<std::string, std::string> problems;
    std::set<std::string> ruled;
    for (const Rule& rule : rules) {
        ruled.insert(rule.name);
        if (!settings.has(rule.name)) {
            if (rule.required) problems[rule.name] = "missing";
            continue;
        }
        try {
            settings.text(rule.name);
        } catch (const SettingsError&) {
            problems[rule.name] = "unresolved";
            continue;
        }
        try {
            if (rule.kind == Kind::Flag) settings.get<bool>(rule.name);
            if (rule.kind == Kind::Real) settings.get<double>(rule.name);
            if (rule.kind == Kind::Integer) {
                const long long value = settings.get<long long>(rule.name);
                if (value < rule.low || value > rule.high) problems[rule.name] = "out of range";
            }
        } catch (const SettingsError&) {
            problems[rule.name] = rule.kind == Kind::Flag ? "not a flag"
                                  : rule.kind == Kind::Real ? "not a number"
                                                            : "not an integer";
        }
    }
    for (const std::string& name : settings.names()) {
        if (ruled.count(name) == 0) problems[name] = "unknown";
    }
    std::vector<std::string> lines;
    for (const auto& [name, problem] : problems) lines.push_back(name + ": " + problem);
    return lines;
}
