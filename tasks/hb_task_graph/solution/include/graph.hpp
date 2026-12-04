#pragma once
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "rules.hpp"

// Thrown by Graph's constructor (rule G5).
class CycleError : public std::runtime_error {
public:
    explicit CycleError(std::vector<std::string> cycle);
    const std::vector<std::string>& cycle() const { return cycle_; }

private:
    std::vector<std::string> cycle_;
};

// ---------------------------------------------------------------------------
// The dependency graph of a set of rules
//
//   G1  The nodes are the targets of the rules and every name that a rule
//       lists as a dependency. A node that no rule builds is a source.
//   G2  order() lists every node once, each one after all the nodes it
//       depends on. Many orders do that. order() returns the one that comes
//       first when two orders are compared name by name, alphabetically, the
//       way two words are compared letter by letter.
//   G3  order_for(goal) does the same for the goal together with everything
//       it depends on, directly or indirectly, and lists no other node. An
//       unknown goal throws std::out_of_range.
//   G4  Two rules for the same target make the constructor throw
//       std::invalid_argument.
//   G5  A dependency cycle makes the constructor throw CycleError. cycle()
//       names the members of one cycle, each once. It starts with the
//       member that is alphabetically smallest, and every name is followed
//       by the member it depends on, so the last one depends on the first.
//       A target that depends on itself is a cycle with one member.
//   G6  dependents(name) lists every node that depends on `name`, directly or
//       indirectly, in alphabetical order, and never `name` itself.
// ---------------------------------------------------------------------------
class Graph {
public:
    explicit Graph(const std::vector<Rule>& rules);

    bool has(const std::string& name) const { return deps_.count(name) != 0; }
    bool is_source(const std::string& name) const { return has(name) && rules_.count(name) == 0; }

    // The rule that builds `name`. Throws std::out_of_range for a source and
    // for a name that is not a node.
    const Rule& rule(const std::string& name) const { return rules_.at(name); }

    std::vector<std::string> order() const;
    std::vector<std::string> order_for(const std::string& goal) const;
    std::vector<std::string> dependents(const std::string& name) const;

    // Calls fn(dep) for every direct dependency of `name`, in the order the
    // rule lists them. Does nothing for a source.
    template <typename Fn>
    void for_each_dep(const std::string& name, Fn fn) const;

private:
    std::map<std::string, std::vector<std::string>> deps_;
    std::map<std::string, Rule> rules_;
};

template <typename Fn>
void Graph::for_each_dep(const std::string& name, Fn fn) const {
    const auto found = deps_.find(name);
    if (found == deps_.end()) return;
    for (const std::string& dep : found->second) fn(dep);
}

// The names joined by `separator`.
inline std::string join(const std::vector<std::string>& names, const std::string& separator) {
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i != 0) out += separator;
        out += names[i];
    }
    return out;
}
