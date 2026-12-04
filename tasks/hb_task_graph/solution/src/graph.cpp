#include "graph.hpp"

#include <algorithm>
#include <set>

namespace {

using Deps = std::map<std::string, std::vector<std::string>>;

const std::vector<std::string>& deps_of(const Deps& deps, const std::string& name) {
    static const std::vector<std::string> none;
    const auto found = deps.find(name);
    return found == deps.end() ? none : found->second;
}

// Depth-first walk that throws when it meets a node of the path it is on.
void walk(const Deps& deps, const std::string& name, std::set<std::string>& done, std::vector<std::string>& path) {
    if (done.count(name) != 0) return;
    const auto on_path = std::find(path.begin(), path.end(), name);
    if (on_path != path.end()) {
        std::vector<std::string> cycle(on_path, path.end());
        std::rotate(cycle.begin(), std::min_element(cycle.begin(), cycle.end()), cycle.end());
        throw CycleError(cycle);
    }
    path.push_back(name);
    for (const std::string& dep : deps_of(deps, name)) walk(deps, dep, done, path);
    path.pop_back();
    done.insert(name);
}

void collect(const Deps& deps, const std::string& name, std::set<std::string>& wanted) {
    if (!wanted.insert(name).second) return;
    for (const std::string& dep : deps_of(deps, name)) collect(deps, dep, wanted);
}

std::vector<std::string> ordered(const Deps& deps, const std::set<std::string>& wanted) {
    std::map<std::string, std::set<std::string>> waiting_for;
    std::set<std::string> ready;
    for (const std::string& name : wanted) {
        const std::vector<std::string>& needs = deps_of(deps, name);
        waiting_for[name] = std::set<std::string>(needs.begin(), needs.end());
        if (needs.empty()) ready.insert(name);
    }
    std::vector<std::string> out;
    while (!ready.empty()) {
        const std::string next = *ready.begin();
        ready.erase(ready.begin());
        out.push_back(next);
        for (auto& [name, needs] : waiting_for) {
            if (needs.erase(next) != 0 && needs.empty()) ready.insert(name);
        }
    }
    return out;
}

}  // namespace

CycleError::CycleError(std::vector<std::string> cycle)
    : std::runtime_error("dependency cycle: " + join(cycle, " -> ")), cycle_(std::move(cycle)) {}

Graph::Graph(const std::vector<Rule>& rules) {
    for (const Rule& rule : rules) {
        if (!rules_.emplace(rule.target, rule).second) {
            throw std::invalid_argument("two rules build '" + rule.target + "'");
        }
        deps_[rule.target] = rule.deps;
        for (const std::string& dep : rule.deps) deps_.try_emplace(dep);
    }
    std::set<std::string> done;
    std::vector<std::string> path;
    for (const auto& [name, needs] : deps_) walk(deps_, name, done, path);
}

std::vector<std::string> Graph::order() const {
    std::set<std::string> all;
    for (const auto& [name, needs] : deps_) all.insert(name);
    return ordered(deps_, all);
}

std::vector<std::string> Graph::order_for(const std::string& goal) const {
    if (!has(goal)) throw std::out_of_range("no node is called '" + goal + "'");
    std::set<std::string> wanted;
    collect(deps_, goal, wanted);
    return ordered(deps_, wanted);
}

std::vector<std::string> Graph::dependents(const std::string& name) const {
    std::vector<std::string> out;
    for (const auto& [other, needs] : deps_) {
        if (other == name) continue;
        std::set<std::string> below;
        collect(deps_, other, below);
        if (below.count(name) != 0) out.push_back(other);
    }
    return out;
}
