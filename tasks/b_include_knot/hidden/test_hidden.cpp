#include <string>
#include <utility>
#include <vector>

#include "owner.hpp"
#include "task.hpp"
#include "project.hpp"
#include "mini_test.hpp"

int hours_of(const Owner& owner);
int hours_after_moves();
std::string shout_path(const Task& task);
std::string path_of_new_task();

TEST(headers_work_alone) {
    CHECK_EQ(hours_of(Owner{"o", 7}), 7);
    CHECK_EQ(hours_after_moves(), 2);
    CHECK(path_of_new_task() == "first/t");
    Project p("p", Owner{"o", 1});
    CHECK(shout_path(p.add_task("t", 1)) == "p/t!");
}

TEST(chain_of_moves) {
    Project a("chain", Owner{"o", 9});
    Task& t = a.add_task("t", 1);
    Project b(std::move(a));
    Project c(std::move(b));
    Project d("other", Owner{"o", 9});
    d = std::move(c);
    CHECK(&t.project() == &d);
    CHECK(t.path() == "chain/t");
}

TEST(every_task_follows_the_move) {
    Project a("many", Owner{"o", 100});
    std::vector<Task*> tasks;
    for (int i = 0; i < 5; ++i) tasks.push_back(&a.add_task("t" + std::to_string(i), i));
    Project b(std::move(a));
    for (Task* t : tasks) CHECK(&t->project() == &b);
    CHECK(tasks[4]->path() == "many/t4");
    CHECK_EQ(b.total_hours(), 10);
}

TEST(task_added_after_move_belongs_to_new_object) {
    Project a("n", Owner{"o", 1});
    Project b(std::move(a));
    Task& t = b.add_task("late", 2);
    CHECK(&t.project() == &b);
    CHECK(t.path() == "n/late");
}

TEST(references_stay_valid_across_a_move) {
    Project a("r", Owner{"o", 1});
    const Task& t = a.add_task("kept", 3);
    Project b(std::move(a));
    CHECK(&b.task(0) == &t);
    CHECK(t.title() == "kept");
    CHECK_EQ(t.hours(), 3);
}

TEST(lead_moves_with_project) {
    Project a("l", Owner{"lee", 3});
    Project b("m", Owner{"may", 4});
    b = std::move(a);
    CHECK(b.lead().name == "lee");
    CHECK(b.name() == "l");
}

TEST(priorities_kept) {
    Project a("q", Owner{"o", 1});
    a.add_task("h", 1, Project::Priority::High);
    a.add_task("l", 1, Project::Priority::Low);
    Project b(std::move(a));
    CHECK(b.task(1).priority() == Project::Priority::Low);
    CHECK(b.overloaded());
}

TEST_MAIN
