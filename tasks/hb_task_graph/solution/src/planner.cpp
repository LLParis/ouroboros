#include "planner.hpp"

#include <set>

std::vector<std::string> plan(const Graph& graph, const Stamps& stamps, const std::string& goal) {
    std::vector<std::string> out;
    std::set<std::string> stale;
    for (const std::string& name : graph.order_for(goal)) {
        const auto own = stamps.find(name);
        if (graph.is_source(name)) {
            if (own == stamps.end()) throw MissingSource(name);
            continue;
        }
        bool is_stale = own == stamps.end();
        graph.for_each_dep(name, [&](const std::string& dep) {
            if (stale.count(dep) != 0) is_stale = true;
            const auto theirs = stamps.find(dep);
            if (own == stamps.end() || theirs == stamps.end()) return;
            if (theirs->second > own->second) is_stale = true;
        });
        if (is_stale) {
            stale.insert(name);
            out.push_back(name);
        }
    }
    return out;
}
