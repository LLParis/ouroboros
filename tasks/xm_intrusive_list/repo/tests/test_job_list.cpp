#include <memory>
#include <stdexcept>
#include <vector>

#include "job_list.hpp"
#include "mini_test.hpp"

using Ids = std::vector<int>;

TEST(push_back_keeps_order) {
    Job a(1, 0), b(2, 0), c(3, 0);
    JobList list;
    CHECK(list.empty());
    CHECK(list.front() == nullptr);
    list.push_back(a);
    list.push_back(b);
    list.push_back(c);
    CHECK(list.ids() == (Ids{1, 2, 3}));
    CHECK(list.ids_reversed() == (Ids{3, 2, 1}));
    CHECK_EQ(list.size(), std::size_t(3));
    CHECK(list.front() == &a);
    CHECK(list.back() == &c);
    CHECK(list.next(a) == &b);
    CHECK(list.next(c) == nullptr);
    CHECK(list.prev(a) == nullptr);
}

TEST(push_front_links_both_ways) {
    Job a(1, 0), b(2, 0), c(3, 0);
    JobList list;
    list.push_front(a);
    list.push_front(b);
    list.push_front(c);
    CHECK(list.ids() == (Ids{3, 2, 1}));
    CHECK(list.ids_reversed() == (Ids{1, 2, 3}));
    CHECK(list.back() == &a);
    CHECK(list.prev(a) == &b);
}

TEST(a_removed_job_is_unlinked) {
    auto a = std::make_unique<Job>(1, 0);
    auto b = std::make_unique<Job>(2, 0);
    auto c = std::make_unique<Job>(3, 0);
    JobList list;
    list.push_back(*a);
    list.push_back(*b);
    list.push_back(*c);
    CHECK(list.remove(*b));
    CHECK(!b->is_linked());
    CHECK(!list.remove(*b));
    CHECK(list.ids() == (Ids{1, 3}));
    a.reset();
    c.reset();
    CHECK(list.empty());
    b.reset();
    CHECK(list.empty());
}

TEST(jobs_outlive_their_list) {
    Job a(1, 0), b(2, 0);
    {
        JobList list;
        list.push_back(a);
        list.push_back(b);
        CHECK(a.is_linked());
    }
    CHECK(!a.is_linked());
    CHECK(!b.is_linked());
    JobList again;
    again.push_back(b);
    again.push_back(a);
    CHECK(again.ids() == (Ids{2, 1}));
}

TEST(a_destroyed_job_leaves_the_list) {
    Job a(1, 0), c(3, 0);
    JobList list;
    list.push_back(a);
    {
        Job b(2, 0);
        list.push_back(b);
        list.push_back(c);
        CHECK(list.ids() == (Ids{1, 2, 3}));
    }
    CHECK(list.ids() == (Ids{1, 3}));
    CHECK(list.ids_reversed() == (Ids{3, 1}));
}

TEST(insert_before_a_job) {
    Job a(1, 0), b(2, 0), c(3, 0), d(4, 0);
    JobList list;
    list.push_back(a);
    list.push_back(c);
    list.insert_before(c, b);
    list.insert_before(a, d);
    CHECK(list.ids() == (Ids{4, 1, 2, 3}));
    Job stray(9, 0), other(8, 0);
    bool threw = false;
    try { list.insert_before(stray, other); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CHECK(!other.is_linked());
}

TEST(sort_orders_by_priority) {
    Job a(1, 50), b(2, 10), c(3, 40), d(4, 20), e(5, 30);
    JobList list;
    for (Job* j : {&a, &b, &c, &d, &e}) list.push_back(*j);
    list.sort_by_priority();
    CHECK(list.ids() == (Ids{2, 4, 5, 3, 1}));
    CHECK(list.ids_reversed() == (Ids{1, 3, 5, 4, 2}));
}

TEST(splice_and_remove_if) {
    Job a(1, 0), b(2, 1), c(3, 0), d(4, 1);
    JobList left, right;
    left.push_back(a);
    left.push_back(b);
    right.push_back(c);
    right.push_back(d);
    left.splice_back(right);
    CHECK(right.empty());
    CHECK(left.ids() == (Ids{1, 2, 3, 4}));
    CHECK_EQ(left.remove_if([](const Job& j) { return j.priority == 1; }), std::size_t(2));
    CHECK(left.ids() == (Ids{1, 3}));
    CHECK(!b.is_linked());
    JobList moved(std::move(left));
    CHECK(moved.ids() == (Ids{1, 3}));
    CHECK(left.empty());
}

TEST_MAIN

