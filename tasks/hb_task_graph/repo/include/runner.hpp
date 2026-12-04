#pragma once
#include <functional>
#include <string>
#include <vector>

#include "planner.hpp"

struct Report {
    std::vector<std::string> built;
    std::vector<std::string> failed;
    std::vector<std::string> skipped;
};

// Runs the action of one rule and says whether it succeeded.
using Executor = std::function<bool(const Rule&)>;

// Brings `goal` up to date.
//
//   R1  The targets of plan(graph, stamps, goal) are attempted in plan order,
//       each by one call of exec with its rule.
//   R2  A target whose action succeeds is built. Its entry in `stamps`
//       becomes the time of the build. The clock reads `now` for the first
//       build that succeeds and one more for each build that succeeds after
//       it.
//   R3  A dependency's time may lie ahead of the clock. Even then no target
//       is ever recorded as older than one of its dependencies, and it is
//       not recorded as newer than that rule and R2 require. A plan made
//       right after a run in which nothing failed is therefore always empty.
//   R4  A target whose action fails is failed, and its entry in `stamps` is
//       left as it was. Every target of the plan that depends on a failed
//       target, directly or indirectly, is skipped: its action is not run
//       and its entry is left as it was. All other targets of the plan are
//       attempted as usual.
//   R5  The report lists the built, failed and skipped targets, each list in
//       plan order.
Report run(const Graph& graph, Stamps& stamps, const std::string& goal, const Executor& exec, long now);

// "built: a b; failed: c; skipped: d", each list with its names separated by
// one space, and "-" in place of an empty list.
std::string describe(const Report& report);
