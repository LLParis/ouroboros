#include <algorithm>
#include <list>
#include <memory>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include "job_list.hpp"
#include "mini_test.hpp"

using Ids = std::vector<int>;

TEST(a_growing_vector_of_jobs_stays_listed) {
    std::vector<Job> jobs;
    jobs.reserve(2);
    JobList list;
    for (int i = 0; i < 40; ++i) {
        jobs.emplace_back(i, 0);
        list.push_back(jobs.back());
        CHECK_EQ(list.size(), jobs.size());
        CHECK(list.front() == &jobs.front());
        CHECK(list.back() == &jobs.back());
    }
    Ids want;
    for (int i = 0; i < 40; ++i) want.push_back(i);
    CHECK(list.ids() == want);
    std::reverse(want.begin(), want.end());
    CHECK(list.ids_reversed() == want);
    jobs.erase(jobs.begin() + 5);
    CHECK_EQ(list.size(), std::size_t(39));
    CHECK(list.contains(jobs[5]));
    CHECK_EQ(list.next(jobs[4])->id, 6);
}

TEST(a_move_constructed_job_takes_the_place) {
    Job a(1, 0), b(2, 5), c(3, 0);
    JobList list;
    for (Job* j : {&a, &b, &c}) list.push_back(*j);
    Job b2(std::move(b));
    CHECK(!b.is_linked());
    CHECK(list.contains(b2));
    CHECK(!list.contains(b));
    CHECK(list.next(a) == &b2);
    CHECK(list.prev(c) == &b2);
    CHECK_EQ(list.size(), std::size_t(3));
    Job loose(7, 0);
    Job loose2(std::move(loose));
    CHECK(!loose2.is_linked());
    Job only(4, 0);
    JobList single;
    single.push_back(only);
    Job only2(std::move(only));
    CHECK(single.front() == &only2);
    CHECK(single.back() == &only2);
    CHECK_EQ(single.size(), std::size_t(1));
}

TEST(move_assignment_of_jobs) {
    Job a(1, 0), b(2, 0), c(3, 0), x(8, 0), y(9, 0);
    JobList one, two;
    for (Job* j : {&a, &b, &c}) one.push_back(*j);
    two.push_back(x);
    two.push_back(y);
    static_cast<ListHook&>(x) = std::move(static_cast<ListHook&>(b));
    CHECK(two.ids() == (Ids{9}));
    CHECK(one.ids() == (Ids{1, 8, 3}));
    CHECK(!b.is_linked());
    Job& same = a;
    a = std::move(same);
    CHECK(one.ids() == (Ids{1, 8, 3}));
    CHECK(one.front() == &a);
    Job loose(5, 0);
    c = std::move(loose);
    CHECK(one.ids() == (Ids{1, 8}));
    CHECK(!c.is_linked());
    CHECK_EQ(c.id, 5);
}

TEST(copies_never_join_a_list) {
    Job a(1, 3), b(2, 4);
    JobList list;
    list.push_back(a);
    list.push_back(b);
    Job copy(a);
    CHECK(!copy.is_linked());
    CHECK_EQ(copy.id, 1);
    CHECK_EQ(copy.priority, 3);
    Job loose(7, 7);
    a = loose;
    CHECK(list.ids() == (Ids{7, 2}));
    CHECK(!loose.is_linked());
    loose = b;
    CHECK(!loose.is_linked());
    CHECK_EQ(list.size(), std::size_t(2));
    Job& same = b;
    b = same;
    CHECK(list.back() == &b);
}

TEST(insert_before_edge_cases) {
    Job a(1, 0), b(2, 0), c(3, 0), d(4, 0);
    JobList list, other;
    for (Job* j : {&a, &b, &c}) list.push_back(*j);
    list.insert_before(b, b);
    CHECK(list.ids() == (Ids{1, 2, 3}));
    CHECK(list.ids_reversed() == (Ids{3, 2, 1}));
    list.insert_before(a, a);
    list.insert_before(c, c);
    CHECK(list.ids() == (Ids{1, 2, 3}));
    list.insert_before(a, c);
    CHECK(list.ids() == (Ids{3, 1, 2}));
    list.insert_before(b, a);
    CHECK(list.ids() == (Ids{3, 1, 2}));
    list.insert_before(c, b);
    CHECK(list.ids() == (Ids{2, 3, 1}));
    other.push_back(d);
    list.insert_before(a, d);
    CHECK(other.empty());
    CHECK(list.ids() == (Ids{2, 3, 4, 1}));
    bool threw = false;
    Job stray(9, 0);
    try { other.insert_before(a, stray); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { other.insert_before(stray, stray); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CHECK(!stray.is_linked());
    CHECK(list.ids_reversed() == (Ids{1, 4, 3, 2}));
}

TEST(pushing_a_linked_job_moves_it) {
    Job a(1, 0), b(2, 0), c(3, 0), d(4, 0);
    JobList list, other;
    for (Job* j : {&a, &b, &c}) list.push_back(*j);
    other.push_back(d);
    list.push_back(a);
    CHECK(list.ids() == (Ids{2, 3, 1}));
    list.push_front(a);
    CHECK(list.ids() == (Ids{1, 2, 3}));
    list.push_front(a);
    list.push_back(c);
    CHECK(list.ids() == (Ids{1, 2, 3}));
    other.push_front(b);
    CHECK(list.ids() == (Ids{1, 3}));
    CHECK(other.ids() == (Ids{2, 4}));
    list.push_back(d);
    CHECK(other.ids_reversed() == (Ids{2}));
    CHECK(list.ids_reversed() == (Ids{4, 3, 1}));
}

TEST(moving_an_empty_list) {
    // Heap lists, deleted only once the checks passed.
    JobList* source_ptr = new JobList;
    JobList* moved_ptr = new JobList(std::move(*source_ptr));
    JobList& source = *source_ptr;
    JobList& moved = *moved_ptr;
    CHECK(moved.empty());
    CHECK_EQ(moved.size(), std::size_t(0));
    CHECK(moved.front() == nullptr);
    CHECK(moved.back() == nullptr);
    CHECK(source.empty());
    Job a(1, 0), b(2, 0);
    moved.push_back(a);
    source.push_back(b);
    CHECK(moved.ids() == (Ids{1}));
    CHECK(source.ids() == (Ids{2}));
    CHECK(moved.ids_reversed() == (Ids{1}));
    delete source_ptr;
    CHECK(moved.ids() == (Ids{1}));
    delete moved_ptr;
    CHECK(!a.is_linked());
}

TEST(moving_a_full_list) {
    Job a(1, 0), b(2, 0), c(3, 0);
    auto source = std::make_unique<JobList>();
    for (Job* j : {&a, &b, &c}) source->push_back(*j);
    JobList moved(std::move(*source));
    CHECK(source->empty());
    Job d(4, 0);
    source->push_back(d);
    source.reset();
    CHECK(!d.is_linked());
    CHECK(moved.ids() == (Ids{1, 2, 3}));
    CHECK(moved.ids_reversed() == (Ids{3, 2, 1}));
    CHECK(moved.front() == &a);
    CHECK(moved.prev(a) == nullptr);
    CHECK(moved.next(c) == nullptr);
}

TEST(remove_only_from_this_list) {
    Job a(1, 0), b(2, 0), c(3, 0), loose(4, 0);
    JobList list, other;
    list.push_back(a);
    other.push_back(b);
    other.push_back(c);
    CHECK(!list.remove(b));
    CHECK(b.is_linked());
    CHECK(other.ids() == (Ids{2, 3}));
    CHECK(!list.remove(loose));
    CHECK(other.remove(b));
    CHECK(!other.remove(b));
    CHECK(other.remove(c));
    CHECK(other.empty());
    CHECK(list.ids() == (Ids{1}));
}

TEST(sort_keeps_equal_jobs_in_order) {
    std::vector<std::unique_ptr<Job>> jobs;
    const int pri[] = {3, 1, 2, 3, 1, 2, 2, 3, 1, 1, 0, 3};
    JobList list;
    for (int i = 0; i < 12; ++i) {
        jobs.push_back(std::make_unique<Job>(i, pri[i]));
        list.push_back(*jobs.back());
    }
    list.sort_by_priority();
    CHECK(list.ids() == (Ids{10, 1, 4, 8, 9, 2, 5, 6, 0, 3, 7, 11}));
    CHECK(list.ids_reversed() == (Ids{11, 7, 3, 0, 6, 5, 2, 9, 8, 4, 1, 10}));
    list.sort_by_priority();
    CHECK(list.ids() == (Ids{10, 1, 4, 8, 9, 2, 5, 6, 0, 3, 7, 11}));
    for (auto& j : jobs) j->priority = 5;
    list.sort_by_priority();
    CHECK(list.ids() == (Ids{10, 1, 4, 8, 9, 2, 5, 6, 0, 3, 7, 11}));
    JobList none;
    none.sort_by_priority();
    CHECK(none.empty());
}

TEST(splice_edge_cases) {
    Job a(1, 0), b(2, 0), c(3, 0);
    JobList list, other;
    list.push_back(a);
    list.push_back(b);
    list.splice_back(list);
    CHECK(list.ids() == (Ids{1, 2}));
    CHECK(list.ids_reversed() == (Ids{2, 1}));
    list.splice_back(other);
    CHECK(list.ids() == (Ids{1, 2}));
    other.splice_back(list);
    CHECK(list.empty());
    CHECK(other.ids() == (Ids{1, 2}));
    list.push_back(c);
    list.splice_back(other);
    CHECK(list.ids() == (Ids{3, 1, 2}));
    CHECK(list.ids_reversed() == (Ids{2, 1, 3}));
    CHECK(other.front() == nullptr);
}

TEST(remove_if_reports_and_unlinks) {
    std::vector<std::unique_ptr<Job>> jobs;
    JobList list;
    for (int i = 0; i < 10; ++i) {
        jobs.push_back(std::make_unique<Job>(i, i % 3));
        list.push_back(*jobs.back());
    }
    CHECK_EQ(list.remove_if([](const Job& j) { return j.priority == 0; }), std::size_t(4));
    CHECK(list.ids() == (Ids{1, 2, 4, 5, 7, 8}));
    for (int i = 0; i < 10; ++i) CHECK_EQ(jobs[i]->is_linked(), i % 3 != 0);
    CHECK_EQ(list.remove_if([](const Job&) { return false; }), std::size_t(0));
    CHECK_EQ(list.remove_if([](const Job&) { return true; }), std::size_t(6));
    CHECK(list.empty());
    CHECK_EQ(list.remove_if([](const Job&) { return true; }), std::size_t(0));
}

TEST(random_operations_match_a_model) {
    std::mt19937 gen(8642);
    std::vector<std::unique_ptr<Job>> jobs(24);
    auto lists = std::make_unique<JobList[]>(2);
    std::list<int> model[2];
    auto drop = [&](int id) { model[0].remove(id); model[1].remove(id); };
    for (int step = 0; step < 5000; ++step) {
        int id = static_cast<int>(gen() % 24);
        int w = static_cast<int>(gen() % 2);
        std::unique_ptr<Job>& j = jobs[id];
        switch (gen() % 8) {
            case 0: drop(id); j = std::make_unique<Job>(id, static_cast<int>(gen() % 4)); break;
            case 1: if (j) { drop(id); lists[w].push_back(*j); model[w].push_back(id); } break;
            case 2: if (j) { drop(id); lists[w].push_front(*j); model[w].push_front(id); } break;
            case 3:
                if (j) {
                    bool in = std::find(model[w].begin(), model[w].end(), id) != model[w].end();
                    CHECK_EQ(lists[w].remove(*j), in);
                    if (in) model[w].remove(id);
                }
                break;
            case 4: {
                int pid = static_cast<int>(gen() % 24);
                auto it = std::find(model[w].begin(), model[w].end(), pid);
                if (j && jobs[pid] && it != model[w].end()) {
                    lists[w].insert_before(*jobs[pid], *j);
                    if (pid != id) { drop(id); model[w].insert(std::find(model[w].begin(), model[w].end(), pid), id); }
                }
                break;
            }
            case 5: drop(id); j.reset(); break;
            case 6:
                if (step % 20 == 0) { lists[w].splice_back(lists[1 - w]); model[w].splice(model[w].end(), model[1 - w]); }
                break;
            default:
                if (step % 10 == 0) {
                    lists[w].sort_by_priority();
                    model[w].sort([&](int x, int y) { return jobs[x]->priority < jobs[y]->priority; });
                }
                break;
        }
        for (int k = 0; k < 2; ++k) {
            Ids want(model[k].begin(), model[k].end());
            CHECK(lists[k].ids() == want);
            std::reverse(want.begin(), want.end());
            CHECK(lists[k].ids_reversed() == want);
        }
    }
    lists.reset();
    for (auto& j : jobs) CHECK(!j || !j->is_linked());
}

TEST_MAIN

