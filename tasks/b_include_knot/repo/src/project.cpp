#include "project.hpp"

#include <utility>

Project::Project(std::string name, Owner lead) : name_(std::move(name)), lead_(std::move(lead)) {}

Task& Project::add_task(std::string title, int hours, Priority priority) {
    tasks_.push_back(std::make_unique<Task>(*this, std::move(title), hours, priority));
    return *tasks_.back();
}
