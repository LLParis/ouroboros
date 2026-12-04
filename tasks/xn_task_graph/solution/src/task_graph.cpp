#include "task_graph.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

std::size_t TaskGraph::add_task(std::function<void()> fn, const std::vector<std::size_t>& deps) {
    if (!fn) throw std::invalid_argument("add_task: empty function");
    const std::size_t id = nodes_.size();
    std::vector<std::size_t> unique = deps;
    std::sort(unique.begin(), unique.end());
    unique.erase(std::unique(unique.begin(), unique.end()), unique.end());
    for (std::size_t dep : unique) {
        if (dep >= id) throw std::invalid_argument("add_task: a task may only depend on earlier tasks");
    }
    for (std::size_t dep : unique) nodes_[dep].dependents.push_back(id);
    Node node;
    node.fn = std::move(fn);
    node.deps = std::move(unique);
    nodes_.push_back(std::move(node));
    return id;
}

const std::vector<std::size_t>& TaskGraph::deps(std::size_t id) const { return nodes_.at(id).deps; }

const std::vector<std::size_t>& TaskGraph::dependents(std::size_t id) const { return nodes_.at(id).dependents; }

void TaskGraph::run_task(std::size_t id) const { nodes_.at(id).fn(); }

std::vector<std::size_t> TaskGraph::levels() const {
    std::vector<std::size_t> level(nodes_.size(), 0);
    for (std::size_t id = 0; id < nodes_.size(); ++id) {
        for (std::size_t dep : nodes_[id].deps) level[id] = std::max(level[id], level[dep] + 1);
    }
    return level;
}

