#ifndef TASK_HPP
#define TASK_HPP

#include <string>

#include "project.hpp"

class Task {
public:
    Task(Project& project, std::string title, int hours, Project::Priority priority);

    const std::string& title() const { return title_; }
    int hours() const { return hours_; }
    Project::Priority priority() const { return priority_; }
    Project& project() const { return *project_; }

    // "<project name>/<title>"
    std::string path() const { return project_->name() + "/" + title_; }

private:
    friend class Project;
    Project* project_;
    std::string title_;
    int hours_;
    Project::Priority priority_;
};

#endif
