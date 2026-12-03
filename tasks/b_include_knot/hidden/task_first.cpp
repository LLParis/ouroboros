#include "task.hpp"
#include "owner.hpp"
#include "project.hpp"

std::string path_of_new_task() {
    Project p("first", Owner{"fay", 1});
    return p.add_task("t", 1).path();
}
