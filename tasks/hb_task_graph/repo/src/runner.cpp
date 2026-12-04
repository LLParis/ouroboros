#include "runner.hpp"

#include <set>

Report run(const Graph& graph, Stamps& stamps, const std::string& goal, const Executor& exec, long now) {
    Report report;
    long clock = now;
    for (const std::string& name : plan(graph, stamps, goal)) {
        if (!exec(graph.rule(name))) {
            report.failed.push_back(name);
            break;
        }
        long time = clock++;
        stamps[name] = time;
        report.built.push_back(name);
    }
    return report;
}

std::string describe(const Report& report) {
    const auto list = [](const std::vector<std::string>& names) { return names.empty() ? "-" : join(names, " "); };
    return "built: " + list(report.built) + "; failed: " + list(report.failed) + "; skipped: " + list(report.skipped);
}
