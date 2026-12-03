#ifndef PROJECT_HPP
#define PROJECT_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "owner.hpp"

class Task;

// A project owns its tasks and hands out references to them. A project can be moved but
// not copied. Tasks belong to their project: after a move, task.project() and task.path()
// refer to the object moved to, and references to the tasks stay valid.
class Project {
public:
    enum class Priority { Low, Normal, High };

    Project(std::string name, Owner lead);
    ~Project();
    Project(Project&& other) noexcept;
    Project& operator=(Project&& other) noexcept;

    const std::string& name() const { return name_; }
    const Owner& lead() const { return lead_; }

    Task& add_task(std::string title, int hours, Priority priority = Priority::Normal);

    std::size_t task_count() const { return tasks_.size(); }
    const Task& task(std::size_t i) const { return *tasks_.at(i); }

    int total_hours() const;

    // True when the tasks need more hours than the lead has in a week.
    bool overloaded() const { return total_hours() > lead_.weekly_hours; }

private:
    void adopt_tasks();
    std::string name_;
    Owner lead_;
    std::vector<std::unique_ptr<Task>> tasks_;
};

#endif
