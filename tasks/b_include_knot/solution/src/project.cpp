#include "project.hpp"

#include <utility>

#include "task.hpp"

Project::Project(std::string name, Owner lead) : name_(std::move(name)), lead_(std::move(lead)) {}

Project::~Project() = default;

Project::Project(Project&& other) noexcept
    : name_(std::move(other.name_)), lead_(std::move(other.lead_)), tasks_(std::move(other.tasks_)) {
    adopt_tasks();
}

Project& Project::operator=(Project&& other) noexcept {
    name_ = std::move(other.name_);
    lead_ = std::move(other.lead_);
    tasks_ = std::move(other.tasks_);
    adopt_tasks();
    return *this;
}

void Project::adopt_tasks() {
    for (auto& t : tasks_) t->project_ = this;
}

Task& Project::add_task(std::string title, int hours, Priority priority) {
    tasks_.push_back(std::make_unique<Task>(*this, std::move(title), hours, priority));
    return *tasks_.back();
}

int Project::total_hours() const {
    int sum = 0;
    for (const auto& t : tasks_) sum += t->hours();
    return sum;
}
