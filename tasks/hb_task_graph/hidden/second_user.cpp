#include "runner.hpp"

std::string names_after(const Graph& graph, const std::string& name) {
    std::string out;
    graph.for_each_dep(name, [&](const std::string& dep) { out += dep + ";"; });
    return out + join(graph.dependents(name), "+");
}
