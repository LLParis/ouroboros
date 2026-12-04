#pragma once
#include <cstddef>
#include <functional>
#include <vector>

// A set of tasks with dependencies between them. Tasks are numbered in the
// order in which they are added, starting at 0, and a task may only depend
// on tasks added before it, so the graph can never contain a cycle.
class TaskGraph {
public:
    // Adds a task and returns its id. `deps` lists the ids of the tasks that
    // must have completed successfully before this one may start; an id that
    // is listed more than once counts once.
    // Throws std::invalid_argument if fn is empty or if a listed id is not
    // the id of an earlier task.
    std::size_t add_task(std::function<void()> fn, const std::vector<std::size_t>& deps);

    std::size_t size() const { return nodes_.size(); }

    // The distinct dependencies of a task, in increasing order.
    const std::vector<std::size_t>& deps(std::size_t id) const;

    // The distinct tasks that list `id` as a dependency, in increasing order.
    const std::vector<std::size_t>& dependents(std::size_t id) const;

    // Calls the task's function on the calling thread; whatever it throws
    // propagates to the caller.
    void run_task(std::size_t id) const;

    // The level of every task: 0 for a task without dependencies, otherwise
    // one more than the largest level among its dependencies (the length of
    // the longest dependency chain that ends in the task).
    std::vector<std::size_t> levels() const;

    // deps, dependents and run_task throw std::out_of_range for an unknown id.

private:
    struct Node {
        std::function<void()> fn;
        std::vector<std::size_t> deps;
        std::vector<std::size_t> dependents;
    };
    std::vector<Node> nodes_;
};

