#include "rules.hpp"

#include <sstream>

namespace {

std::string trimmed(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    const std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

}  // namespace

std::vector<Rule> parse_rules(const std::string& text) {
    std::vector<Rule> rules;
    std::istringstream lines(text);
    std::string raw;
    int number = 0;
    while (std::getline(lines, raw)) {
        ++number;
        const std::string line = trimmed(raw);
        if (line.empty() || line[0] == '#') continue;
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) throw RuleError(number, "a rule needs a ':'");
        Rule rule;
        rule.target = trimmed(line.substr(0, colon));
        if (rule.target.empty()) throw RuleError(number, "a rule needs a target");
        std::string rest = line.substr(colon + 1);
        const std::size_t arrow = rest.find("=>");
        if (arrow != std::string::npos) {
            rule.action = trimmed(rest.substr(arrow + 2));
            rest = rest.substr(0, arrow);
        }
        std::istringstream names(rest);
        std::string dep;
        while (names >> dep) rule.deps.push_back(dep);
        rules.push_back(rule);
    }
    return rules;
}
