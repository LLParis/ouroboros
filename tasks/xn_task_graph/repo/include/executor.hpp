#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "task_graph.hpp"

enum class TaskState {
    Done,     // the task ran and returned
    Failed,   // the task ran and threw
    Skipped,  // the task was not run
};

// What happened in one run. All vectors that are indexed by task id have
// graph.size() entries.
struct RunReport {
    std::vector<TaskState> state;
    // For a Failed task: what() of the exception if it derives from
    // std::exception, and the text "unknown error" for anything else that
    // was thrown (an int, a string, ...). Empty for every other task.
    std::vector<std::string> error;
    // The ids of the tasks that ran (Done or Failed), in the order in which
    // they finished. A task always appears after all of its dependencies.
    std::vector<std::size_t> order;
    std::size_t failed = 0;   // number of Failed tasks
    std::size_t skipped = 0;  // number of Skipped tasks
};

// Runs every task of the graph on `threads` worker threads and returns when
// every task is settled and the workers have been joined.
//
// Rules:
//   - A task is run at most once, and only after ALL of its dependencies are
//     Done.
//   - A task is Skipped exactly when at least one task it depends on,
//     directly or through any chain of dependencies, Failed. Tasks that do
//     not depend on a failed task are unaffected by the failure and run.
//   - Tasks that are ready at the same time run in parallel, on different
//     worker threads, up to `threads` tasks at once and never more. A task
//     that takes long must not keep other ready tasks from starting while a
//     worker is free.
//   - With threads == 1 the tasks run one after another, and whenever more
//     than one task is ready, the one with the smallest id runs first.
//   - Nothing a task throws may escape or terminate the program.
//   - The report must be exact however many tasks finish or fail at the
//     same moment, and the run must be free of data races (the tests run
//     under ThreadSanitizer).
//
// An empty graph gives an empty report. Throws std::invalid_argument if
// threads == 0.
RunReport run_graph(const TaskGraph& graph, std::size_t threads);

