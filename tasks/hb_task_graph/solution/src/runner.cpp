#include "runner.hpp"

#include <set>

Report run(const Graph& graph, Stamps& stamps, const std::string& goal, const Executor& exec, long now) {
    Report report;
    long clock = now;
    std::set<std::string> blocked;
    for (const std::string& name : plan(graph, stamps, goal)) {
        bool skip = false;
        graph.for_each_dep(name, [&](const std::string& dep) {
            if (blocked.count(dep) != 0) skip = true;
        });
        if (skip) {
            blocked.insert(name);
            report.skipped.push_back(name);
            continue;
        }
        if (!exec(graph.rule(name))) {
            blocked.insert(name);
            report.failed.push_back(name);
            continue;
        }
        long time = clock++;
        graph.for_each_dep(name, [&](const std::string& dep) {
            const auto theirs = stamps.find(dep);
            if (theirs != stamps.end() && theirs->second > time) time = theirs->second;
        });
        stamps[name] = time;
        report.built.push_back(name);
    }
    return report;
}

std::string describe(const Report& report) {
    const auto list = [](const std::vector<std::string>& names) { return names.empty() ? "-" : join(names, " "); };
    return "built: " + list(report.built) + "; failed: " + list(report.failed) + "; skipped: " + list(report.skipped);
}
