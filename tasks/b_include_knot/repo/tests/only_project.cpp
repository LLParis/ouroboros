#include "project.hpp"

int hours_in_throwaway_project() {
    Project p("throwaway", Owner{"sam", 40});
    p.add_task("a", 2);
    p.add_task("b", 3);
    return p.total_hours();
}
