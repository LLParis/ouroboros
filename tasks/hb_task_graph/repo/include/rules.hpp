#pragma once
#include <stdexcept>
#include <string>
#include <vector>

// One line of a rules file:
//
//     <target>: <dep> <dep> ... => <action>
//
// The dependencies may be missing, and so may "=> <action>", which leaves the
// action empty. Empty lines and lines that start with '#' are skipped.
struct Rule {
    std::string target;
    std::vector<std::string> deps;
    std::string action;
};

class RuleError : public std::runtime_error {
public:
    RuleError(int line, const std::string& what)
        : std::runtime_error("line " + std::to_string(line) + ": " + what), line_(line) {}
    int line() const { return line_; }

private:
    int line_;
};

// The rules of the text, in the order they are written. A line without ':' or
// without a target throws RuleError with its line number, counted from 1.
std::vector<Rule> parse_rules(const std::string& text);
