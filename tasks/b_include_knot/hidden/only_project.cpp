#include "project.hpp"

#include <utility>

int hours_after_moves() {
    Project p("x", Owner{"o", 5});
    p.add_task("a", 2);
    Project q(std::move(p));
    Project r("y", Owner{"o2", 5});
    r = std::move(q);
    return r.total_hours();
}
