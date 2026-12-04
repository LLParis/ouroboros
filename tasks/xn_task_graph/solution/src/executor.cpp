#include "executor.hpp"

#include <exception>
#include <mutex>
#include <stdexcept>
#include <thread>

#include "ready_queue.hpp"

RunReport run_graph(const TaskGraph& graph, std::size_t threads) {
    if (threads == 0) throw std::invalid_argument("run_graph: need at least one thread");
    const std::size_t n = graph.size();
    RunReport report;
    report.state.assign(n, TaskState::Skipped);
    report.error.assign(n, std::string());
    if (n == 0) return report;

    // Shared bookkeeping, guarded by `mutex`.
    std::mutex mutex;
    std::vector<std::size_t> pending(n, 0);  // dependencies that have not settled yet
    std::vector<char> poisoned(n, 0);        // some dependency did not complete
    std::size_t settled = 0;
    ReadyQueue ready;
    for (std::size_t id = 0; id < n; ++id) {
        pending[id] = graph.deps(id).size();
        if (pending[id] == 0) ready.push(id);
    }

    auto worker = [&] {
        for (;;) {
            const std::optional<std::size_t> next = ready.pop();
            if (!next.has_value()) return;
            const std::size_t id = *next;
            bool skip = false;
            {
                std::lock_guard<std::mutex> lock(mutex);
                skip = poisoned[id] != 0;
            }
            TaskState outcome = TaskState::Skipped;
            std::string message;
            if (!skip) {
                try {
                    graph.run_task(id);
                    outcome = TaskState::Done;
                } catch (const std::exception& e) {
                    outcome = TaskState::Failed;
                    message = e.what();
                } catch (...) {
                    outcome = TaskState::Failed;
                    message = "unknown error";
                }
            }
            std::lock_guard<std::mutex> lock(mutex);
            report.state[id] = outcome;
            report.error[id] = message;
            if (outcome != TaskState::Skipped) report.order.push_back(id);
            if (outcome == TaskState::Failed) ++report.failed;
            if (outcome == TaskState::Skipped) ++report.skipped;
            for (std::size_t dependent : graph.dependents(id)) {
                if (outcome == TaskState::Failed) poisoned[dependent] = 1;
                if (outcome == TaskState::Skipped) poisoned[dependent] = 1;
                if (--pending[dependent] == 0) ready.push(dependent);
            }
            if (++settled == n) ready.close();
        }
    };

    std::vector<std::thread> pool;
    pool.reserve(threads);
    for (std::size_t t = 0; t < threads; ++t) pool.emplace_back(worker);
    for (std::thread& t : pool) t.join();
    return report;
}
