#include <deque>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "chunked_deque.hpp"
#include "mini_test.hpp"
#include "tracked.hpp"

static std::string word(int i) { return "hidden deque element number " + std::to_string(i) + ", heap sized"; }

template <class D>
static bool holds(D& d, const std::vector<int>& want) {
    if (d.size() != want.size()) return false;
    for (std::size_t i = 0; i < want.size(); ++i) {
        if (d[i].value != want[i]) return false;
    }
    return true;
}

TEST(push_back_failure_at_a_chunk_edge) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> d;
        Tracked extra(99);
        Tracked::fuse = 1;
        bool threw = false;
        try { d.push_back(extra); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(d.chunk_count(), std::size_t(0));
        CHECK_EQ(d.size(), std::size_t(0));
        for (int i = 0; i < 8; ++i) d.push_back(Tracked(i));
        Tracked::fuse = 1;
        threw = false;
        try { d.push_back(extra); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(d.chunk_count(), std::size_t(1));
        CHECK(holds(d, {0, 1, 2, 3, 4, 5, 6, 7}));
        d.push_back(extra);
        CHECK_EQ(d.chunk_count(), std::size_t(2));
        CHECK_EQ(d.back().value, 99);
        CHECK_EQ(Tracked::live, 10);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(push_front_failure_at_a_chunk_edge) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> d;
        Tracked extra(77);
        Tracked::fuse = 1;
        bool threw = false;
        try { d.push_front(extra); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(d.chunk_count(), std::size_t(0));
        for (int i = 0; i < 8; ++i) d.push_back(Tracked(i));
        Tracked::fuse = 1;
        threw = false;
        try { d.push_front(extra); } catch (const std::runtime_error&) { threw = true; }
        CHECK(threw);
        CHECK_EQ(d.chunk_count(), std::size_t(1));
        CHECK(holds(d, {0, 1, 2, 3, 4, 5, 6, 7}));
        d.pop_front();
        d.push_front(extra);
        CHECK_EQ(d.chunk_count(), std::size_t(1));
        d.push_front(extra);
        CHECK_EQ(d.chunk_count(), std::size_t(2));
        CHECK(holds(d, {77, 77, 1, 2, 3, 4, 5, 6, 7}));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(an_empty_deque_has_no_chunks) {
    ChunkedDeque<std::string> d;
    d.push_front(word(1));
    CHECK_EQ(d.chunk_count(), std::size_t(1));
    d.pop_back();
    CHECK_EQ(d.chunk_count(), std::size_t(0));
    for (int i = 0; i < 8; ++i) d.push_back(word(i));
    CHECK_EQ(d.chunk_count(), std::size_t(1));
    for (int i = 0; i < 5; ++i) d.pop_front();
    for (int i = 0; i < 3; ++i) d.pop_back();
    CHECK_EQ(d.chunk_count(), std::size_t(0));
    d.push_back(word(8));
    d.push_back(word(9));
    d.pop_front();
    d.pop_front();
    CHECK_EQ(d.chunk_count(), std::size_t(0));
    for (int i = 0; i < 8; ++i) d.push_back(word(i));
    CHECK_EQ(d.chunk_count(), std::size_t(1));
    d.push_front(word(-1));
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    for (int i = 0; i < 8; ++i) CHECK(d[i + 1] == word(i));
}

TEST(placement_of_the_first_element) {
    ChunkedDeque<int> d;
    d.push_front(1);
    d.push_back(2);
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    CHECK(&d[1] != &d[0] + 1);
    d.clear();
    CHECK_EQ(d.chunk_count(), std::size_t(0));
    d.push_back(1);
    for (int i = 2; i <= 8; ++i) {
        d.push_back(i);
        CHECK(&d[i - 1] == &d[0] + (i - 1));
    }
    d.push_front(0);
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    for (int i = 0; i < 7; ++i) d.push_front(-1 - i);
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    CHECK(&d[7] == &d[0] + 7);
    CHECK_EQ(d[7], 0);
}

TEST(copy_of_a_deque_used_at_both_ends) {
    ChunkedDeque<std::string> a;
    for (int i = 0; i < 9; ++i) a.push_back(word(i));
    for (int i = 0; i < 3; ++i) a.push_front(word(-1 - i));
    for (int i = 0; i < 7; ++i) a.push_back(word(9 + i));
    CHECK_EQ(a.chunk_count(), std::size_t(3));
    ChunkedDeque<std::string> b(a);
    CHECK_EQ(b.size(), std::size_t(19));
    CHECK_EQ(b.chunk_count(), std::size_t(3));
    for (int i = 0; i < 19; ++i) CHECK(b[i] == word(i - 3));
    CHECK(&b[7] == &b[0] + 7);
    a.pop_front();
    a.pop_front();
    a.pop_front();
    a.pop_front();
    ChunkedDeque<std::string> c(a);
    CHECK_EQ(c.size(), std::size_t(15));
    CHECK_EQ(c.chunk_count(), std::size_t(2));
    for (int i = 0; i < 15; ++i) CHECK(c[i] == word(i + 1));
    ChunkedDeque<std::string> none;
    ChunkedDeque<std::string> d(none);
    CHECK_EQ(d.chunk_count(), std::size_t(0));
}

TEST(a_failed_copy_leaks_nothing) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> a;
        for (int i = 0; i < 20; ++i) a.push_back(Tracked(i));
        for (int burn : {1, 9, 20}) {
            Tracked::fuse = burn;
            bool threw = false;
            try { ChunkedDeque<Tracked> b(a); } catch (const std::runtime_error&) { threw = true; }
            Tracked::fuse = 0;
            CHECK(threw);
            CHECK_EQ(Tracked::live, 20);
        }
        ChunkedDeque<Tracked> c;
        for (int i = 0; i < 3; ++i) c.push_front(Tracked(50 + i));
        Tracked* where = &c[0];
        Tracked::fuse = 12;
        bool threw = false;
        try { c = a; } catch (const std::runtime_error&) { threw = true; }
        Tracked::fuse = 0;
        CHECK(threw);
        CHECK(holds(c, {52, 51, 50}));
        CHECK(&c[0] == where);
        CHECK_EQ(Tracked::live, 23);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(erase_keeps_the_longer_side_in_place) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> d;
        for (int i = 0; i < 20; ++i) d.push_back(Tracked(i));
        Tracked* p5 = &d[5];
        Tracked* p19 = &d[19];
        d.erase(3);
        CHECK(&d[4] == p5);
        CHECK(&d[18] == p19);
        CHECK_EQ(p5->value, 5);
        CHECK_EQ(d[0].value, 0);
        CHECK_EQ(d[2].value, 2);
        CHECK_EQ(d[3].value, 4);
        Tracked* p0 = &d[0];
        d.erase(15);
        CHECK(&d[0] == p0);
        CHECK(&d[4] == p5);
        CHECK_EQ(d[15].value, 17);
        CHECK_EQ(d.size(), std::size_t(18));
        CHECK_EQ(Tracked::live, 18);
        d.erase(0);
        CHECK(&d[3] == p5);
        CHECK_EQ(d[0].value, 1);
        while (d.size() > 1) d.erase(d.size() / 2);
        d.erase(0);
        CHECK_EQ(d.chunk_count(), std::size_t(0));
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(erase_at_the_front_frees_chunks) {
    ChunkedDeque<std::string> d;
    for (int i = 0; i < 17; ++i) d.push_back(word(i));
    CHECK_EQ(d.chunk_count(), std::size_t(3));
    for (int i = 0; i < 8; ++i) d.erase(1);
    CHECK_EQ(d.chunk_count(), std::size_t(2));
    CHECK(d[0] == word(0));
    for (int i = 1; i < 9; ++i) CHECK(d[i] == word(i + 8));
}

TEST(a_moved_deque_keeps_the_same_objects) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> a;
        for (int i = 0; i < 11; ++i) a.push_back(Tracked(i));
        a.push_front(Tracked(-1));
        Tracked* first = &a[0];
        Tracked* last = &a[11];
        int moves = Tracked::moves, copies = Tracked::copies;
        ChunkedDeque<Tracked> b(std::move(a));
        CHECK_EQ(Tracked::moves, moves);
        CHECK_EQ(Tracked::copies, copies);
        CHECK(&b[0] == first);
        CHECK(&b[11] == last);
        CHECK_EQ(b.chunk_count(), std::size_t(3));
        CHECK_EQ(a.size(), std::size_t(0));
        CHECK_EQ(a.chunk_count(), std::size_t(0));
        a.push_back(Tracked(5));
        a.push_back(Tracked(6));
        CHECK(&a[1] == &a[0] + 1);
        CHECK_EQ(a.chunk_count(), std::size_t(1));
        CHECK_EQ(Tracked::live, 14);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(move_and_self_assignment) {
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> a, b;
        for (int i = 0; i < 10; ++i) a.push_back(Tracked(i));
        for (int i = 0; i < 4; ++i) b.push_front(Tracked(40 + i));
        Tracked* where = &b[2];
        a = std::move(b);
        CHECK_EQ(Tracked::live, 4);
        CHECK(&a[2] == where);
        CHECK_EQ(b.chunk_count(), std::size_t(0));
        ChunkedDeque<Tracked>& same = a;
        a = std::move(same);
        CHECK(holds(a, {43, 42, 41, 40}));
        a = same;
        CHECK(holds(a, {43, 42, 41, 40}));
        CHECK(&a[2] == where);
        CHECK_EQ(Tracked::live, 4);
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST(references_survive_pushes_at_both_ends) {
    ChunkedDeque<std::string> d;
    d.push_back(word(0));
    std::string* anchor = &d[0];
    for (int i = 1; i <= 600; ++i) {
        d.push_back(word(i));
        d.push_front(word(-i));
    }
    CHECK(&d[600] == anchor);
    CHECK(*anchor == word(0));
    for (int i = 0; i < 1201; ++i) CHECK(d[i] == word(i - 600));
    for (int i = 0; i < 590; ++i) {
        d.pop_back();
        d.pop_front();
    }
    CHECK(&d[10] == anchor);
    CHECK_EQ(d.chunk_count(), std::size_t(4));
}

TEST(pushing_own_elements) {
    ChunkedDeque<std::string> d;
    for (int i = 0; i < 8; ++i) d.push_back(word(i));
    d.push_back(d[0]);
    d.push_front(d.back());
    d.push_front(d[8]);
    CHECK_EQ(d.size(), std::size_t(11));
    CHECK(d[0] == word(7));
    CHECK(d[1] == word(0));
    CHECK(d[10] == word(0));
    for (int i = 0; i < 40; ++i) d.push_front(d[d.size() / 2]);
    for (int i = 0; i < 40; ++i) d.push_back(d[i]);
    CHECK_EQ(d.size(), std::size_t(91));
    CHECK(d[41] == word(0));
}

TEST(random_operations_match_a_model) {
    std::mt19937 gen(2468);
    Tracked::reset_counters();
    {
        ChunkedDeque<Tracked> d;
        std::deque<int> model;
        std::size_t head = 0;
        for (int step = 0; step < 6000; ++step) {
            unsigned op = gen() % 12;
            if (op < 3) {
                if (model.empty()) head = 0;
                d.push_back(Tracked(step));
                model.push_back(step);
            } else if (op < 6) {
                head = model.empty() ? 7 : (head + 7) % 8;
                d.push_front(Tracked(step));
                model.push_front(step);
            } else if (op < 8) {
                if (model.empty()) continue;
                d.pop_back();
                model.pop_back();
            } else if (op < 10) {
                if (model.empty()) continue;
                d.pop_front();
                model.pop_front();
                head = (head + 1) % 8;
            } else if (op == 10) {
                if (model.empty()) continue;
                std::size_t i = gen() % model.size();
                if (i < model.size() / 2) head = (head + 1) % 8;
                d.erase(i);
                model.erase(model.begin() + static_cast<std::ptrdiff_t>(i));
            } else if (step % 50 == 0) {
                ChunkedDeque<Tracked> copy(d);
                CHECK_EQ(copy.chunk_count(), (model.size() + 7) / 8);
                d = std::move(copy);
                head = 0;
            }
            if (model.empty()) head = 0;
            CHECK_EQ(d.size(), model.size());
            CHECK_EQ(d.chunk_count(), model.empty() ? std::size_t(0) : (head + model.size() + 7) / 8);
            CHECK_EQ(Tracked::live, static_cast<int>(model.size()));
            if (!model.empty()) {
                std::size_t i = gen() % model.size();
                CHECK_EQ(d[i].value, model[i]);
                CHECK_EQ(d.front().value, model.front());
                CHECK_EQ(d.back().value, model.back());
            }
        }
    }
    CHECK_EQ(Tracked::live, 0);
}

TEST_MAIN

