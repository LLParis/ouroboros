#include "task.hpp"

#include <utility>

Task::Task(Project& project, std::string title, int hours, Project::Priority priority)
    : project_(&project), title_(std::move(title)), hours_(hours), priority_(priority) {}
