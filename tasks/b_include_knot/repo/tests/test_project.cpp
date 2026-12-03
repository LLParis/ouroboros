#include <memory>
#include <type_traits>
#include <utility>

#include "project.hpp"
#include "task.hpp"
#include "mini_test.hpp"

int hours_in_throwaway_project();

static Project make_demo() {
    Project p("demo", Owner{"ana", 8});
    p.add_task("write", 6, Project::Priority::High);
    p.add_task("test", 3);
    return p;
}

TEST(tasks_know_their_project) {
    Project p("alpha", Owner{"ana", 10});
    Task& t = p.add_task("write", 4);
    CHECK(t.path() == "alpha/write");
    CHECK(&t.project() == &p);
    CHECK(t.priority() == Project::Priority::Normal);
}

TEST(hours_and_overload) {
    Project p("alpha", Owner{"ana", 5});
    p.add_task("a", 2);
    CHECK(!p.overloaded());
    p.add_task("b", 4);
    CHECK_EQ(p.total_hours(), 6);
    CHECK(p.overloaded());
}

TEST(project_returned_by_value) {
    const Project d = make_demo();
    CHECK_EQ(d.task_count(), std::size_t(2));
    CHECK(d.task(0).priority() == Project::Priority::High);
    CHECK(d.overloaded());
}

TEST(unit_seeing_only_project_header) { CHECK_EQ(hours_in_throwaway_project(), 5); }

TEST(move_construct_carries_tasks) {
    auto a = std::make_unique<Project>("alpha", Owner{"ana", 10});
    Task& t = a->add_task("write", 4);
    Project b(std::move(*a));
    a.reset();
    CHECK(&t.project() == &b);
    CHECK(t.path() == "alpha/write");
    CHECK_EQ(b.total_hours(), 4);
}

TEST(move_assign_carries_tasks) {
    auto a = std::make_unique<Project>("alpha", Owner{"ana", 10});
    Task& t = a->add_task("write", 4);
    Project b("beta", Owner{"bo", 10});
    b.add_task("old", 1);
    b = std::move(*a);
    a.reset();
    CHECK(&t.project() == &b);
    CHECK(t.path() == "alpha/write");
    CHECK_EQ(b.task_count(), std::size_t(1));
}

TEST(not_copyable) {
    static_assert(!std::is_copy_constructible_v<Project>);
    static_assert(!std::is_copy_assignable_v<Project>);
    static_assert(std::is_move_constructible_v<Project>);
    CHECK(std::is_move_assignable_v<Project>);
}

TEST_MAIN
