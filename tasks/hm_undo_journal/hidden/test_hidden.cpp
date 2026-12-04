#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "cell_store.hpp"
#include "mini_test.hpp"
#include "txn.hpp"

using Cells = std::vector<std::string>;

static std::string text(int i) { return "a cell value that does not fit a small string, #" + std::to_string(i); }

static Cells base(int n) {
    Cells c;
    for (int i = 0; i < n; ++i) c.push_back(text(i));
    return c;
}

static void fill(CellStore& s, int n) {
    for (int i = 0; i < n; ++i) s.push_back(text(i));
}

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

TEST(overwrites_are_undone_wherever_the_cells_have_moved) {
    for (int grow : {0, 1, 5, 200}) {
        CellStore s;
        fill(s, 4);
        Savepoint sp = s.begin();
        s.set(3, "x");
        s.set(0, "y");
        for (int i = 0; i < grow; ++i) s.insert(static_cast<std::size_t>(i % 3), text(1000 + i));
        s.set(1, "z");
        s.erase(0);
        s.rollback(sp);
        CHECK(s.cells() == base(4));
    }
    CellStore s;
    fill(s, 2);
    Savepoint sp = s.begin();
    s.set(0, "a");
    s.set(0, "b");
    s.set(0, "c");
    s.rollback(sp);
    CHECK(s.cells() == base(2));
}

TEST(nothing_is_undone_twice) {
    CellStore s;
    fill(s, 3);
    Savepoint a = s.begin();
    s.insert(1, "one");
    Savepoint b = s.begin();
    s.erase(0);
    s.set(0, "two");
    Savepoint c = s.begin();
    s.push_back("three");
    s.rollback(c);
    CHECK_EQ(s.journal().records(), std::size_t(3));
    s.rollback(b);
    CHECK(s.cells() == (Cells{text(0), "one", text(1), text(2)}));
    CHECK_EQ(s.journal().records(), std::size_t(1));
    s.set(3, "four");
    s.rollback(a);
    CHECK(s.cells() == base(3));
    CHECK_EQ(s.journal().records(), std::size_t(0));
    Savepoint d = s.begin();
    s.erase(2);
    s.rollback(d);
    CHECK(s.cells() == base(3));
}

TEST(a_moved_from_guard_is_finished) {
    CellStore s;
    fill(s, 2);
    {
        Transaction first(s);
        s.set(0, "undone");
        Transaction second(std::move(first));
        CHECK(!first.active());
        CHECK(second.active());
        CHECK(throws<std::logic_error>([&] { first.commit(); }));
        CHECK(throws<std::logic_error>([&] { first.rollback(); }));
        CHECK_EQ(s.journal().depth(), std::size_t(1));
        Transaction third(std::move(second));
        CHECK(!second.active());
    }
    CHECK(s.cells() == base(2));
    CHECK_EQ(s.journal().depth(), std::size_t(0));
}

TEST(clear_can_be_rolled_back) {
    CellStore s;
    fill(s, 5);
    Savepoint sp = s.begin();
    s.set(2, "changed first");
    s.clear();
    CHECK_EQ(s.size(), std::size_t(0));
    s.push_back("after");
    s.rollback(sp);
    CHECK(s.cells() == base(5));
    s.clear();
    CHECK_EQ(s.size(), std::size_t(0));
    CHECK_EQ(s.journal().records(), std::size_t(0));
}

TEST(a_change_that_cannot_be_recorded_does_not_happen) {
    CellStore s(2);
    fill(s, 3);
    Savepoint sp = s.begin();
    s.set(0, "first");
    s.erase(2);
    CHECK(throws<std::length_error>([&] { s.set(1, "refused"); }));
    CHECK(throws<std::length_error>([&] { s.erase(0); }));
    CHECK(throws<std::length_error>([&] { s.push_back("refused"); }));
    CHECK(throws<std::length_error>([&] { s.swap_cells(0, 1); }));
    CHECK(throws<std::length_error>([&] { s.clear(); }));
    CHECK(s.cells() == (Cells{"first", text(1)}));
    CHECK_EQ(s.journal().records(), std::size_t(2));
    s.rollback(sp);
    CHECK(s.cells() == base(3));
    s.set(1, "no transaction, no limit");
    s.set(1, "again");
    s.set(1, "and again");
    CHECK_EQ(s.get(1), std::string("and again"));
}

TEST(swapped_cells_are_swapped_back) {
    CellStore s;
    fill(s, 4);
    Savepoint sp = s.begin();
    s.swap_cells(0, 3);
    s.swap_cells(1, 1);
    s.swap_cells(3, 2);
    s.insert(0, "shift");
    s.swap_cells(0, 4);
    CHECK(s.cells() == (Cells{text(2), text(3), text(1), text(0), "shift"}));
    s.rollback(sp);
    CHECK(s.cells() == base(4));
    CHECK(throws<std::out_of_range>([&] { s.swap_cells(0, 4); }));
}

TEST(work_committed_by_an_inner_transaction_can_still_be_rolled_back) {
    CellStore s;
    fill(s, 3);
    {
        Transaction outer(s);
        s.set(0, "outer change");
        {
            Transaction inner(s);
            s.erase(1);
            s.push_back("inner change");
            inner.commit();
        }
        CHECK_EQ(s.journal().records(), std::size_t(3));
        CHECK_EQ(s.journal().depth(), std::size_t(1));
        CHECK(s.cells() == (Cells{"outer change", text(2), "inner change"}));
    }
    CHECK(s.cells() == base(3));
    Transaction solo(s);
    s.set(2, "kept");
    solo.commit();
    CHECK_EQ(s.journal().records(), std::size_t(0));
    CHECK_EQ(s.get(2), std::string("kept"));
}

TEST(savepoints_that_are_not_open_are_refused) {
    CellStore s;
    fill(s, 2);
    CHECK(throws<std::logic_error>([&] { s.rollback(Savepoint{}); }));
    CHECK(throws<std::logic_error>([&] { s.commit(Savepoint{}); }));
    Savepoint old = s.begin();
    s.set(0, "committed");
    s.commit(old);
    CHECK(throws<std::logic_error>([&] { s.rollback(old); }));
    Savepoint current = s.begin();
    s.set(1, "pending");
    CHECK(throws<std::logic_error>([&] { s.rollback(old); }));
    CHECK(throws<std::logic_error>([&] { s.commit(old); }));
    CHECK(throws<std::logic_error>([&] { s.commit(Savepoint{2, current.serial}); }));
    CHECK_EQ(s.journal().depth(), std::size_t(1));
    CHECK_EQ(s.journal().records(), std::size_t(1));
    CHECK_EQ(s.get(1), std::string("pending"));
    Savepoint inner = s.begin();
    s.rollback(current);
    CHECK(throws<std::logic_error>([&] { s.commit(inner); }));
    CHECK(s.cells() == (Cells{"committed", text(1)}));
    CHECK_EQ(s.journal().depth(), std::size_t(0));
}

TEST(a_guard_finishes_only_once) {
    CellStore s;
    fill(s, 2);
    {
        Transaction outer(s);
        s.set(0, "outer");
        {
            Transaction t(s);
            s.set(1, "inner");
            t.rollback();
            CHECK(!t.active());
            CHECK(throws<std::logic_error>([&] { t.rollback(); }));
            CHECK(throws<std::logic_error>([&] { t.commit(); }));
            CHECK_EQ(s.journal().depth(), std::size_t(1));
        }
        CHECK_EQ(s.journal().depth(), std::size_t(1));
        CHECK_EQ(s.get(0), std::string("outer"));
        outer.commit();
        CHECK(throws<std::logic_error>([&] { outer.commit(); }));
    }
    CHECK(s.cells() == (Cells{"outer", text(1)}));
}

TEST(an_outer_guard_that_finishes_first_closes_the_inner_one) {
    CellStore s;
    fill(s, 2);
    {
        Transaction outer(s);
        s.set(0, "a");
        Transaction inner(s);
        s.set(1, "b");
        outer.rollback();
        CHECK(s.cells() == base(2));
        CHECK(throws<std::logic_error>([&] { inner.commit(); }));
        Transaction later(s);
        s.set(0, "later");
        later.commit();
    }
    CHECK(s.cells() == (Cells{"later", text(1)}));
    CHECK_EQ(s.journal().depth(), std::size_t(0));
}

TEST(a_value_may_come_from_the_store_itself) {
    CellStore s;
    fill(s, 4);
    Savepoint sp = s.begin();
    s.set(0, s.get(3));
    s.set(1, s.get(1));
    s.insert(0, s.get(3));
    for (int i = 0; i < 40; ++i) s.push_back(s.get(1));
    s.insert(2, s.get(s.size() - 1));
    CHECK_EQ(s.get(0), text(3));
    CHECK_EQ(s.get(1), text(3));
    CHECK_EQ(s.get(2), text(3));
    CHECK_EQ(s.get(3), text(1));
    CHECK_EQ(s.get(s.size() - 1), text(3));
    s.rollback(sp);
    CHECK(s.cells() == base(4));
    CHECK(throws<std::out_of_range>([&] { s.get(4); }));
    CHECK(throws<std::out_of_range>([&] { s.set(4, "x"); }));
    CHECK(throws<std::out_of_range>([&] { s.insert(6, "x"); }));
    CHECK(throws<std::out_of_range>([&] { s.erase(4); }));
}

TEST(random_edits_and_nested_transactions_match_snapshots) {
    std::mt19937 gen(5150);
    CellStore s;
    Cells model;
    std::vector<std::pair<Savepoint, Cells>> open;
    for (int step = 0; step < 6000; ++step) {
        unsigned op = gen() % 16;
        const std::size_t n = model.size();
        if (op < 3) {
            const std::size_t at = gen() % (n + 1);
            s.insert(at, text(step));
            model.insert(model.begin() + static_cast<std::ptrdiff_t>(at), text(step));
        } else if (op < 6 && n > 0) {
            const std::size_t at = gen() % n;
            s.set(at, text(step));
            model[at] = text(step);
        } else if (op < 8 && n > 0) {
            const std::size_t at = gen() % n;
            s.erase(at);
            model.erase(model.begin() + static_cast<std::ptrdiff_t>(at));
        } else if (op < 10 && n > 0) {
            const std::size_t a = gen() % n, b = gen() % n;
            s.swap_cells(a, b);
            std::swap(model[a], model[b]);
        } else if (op == 10 && step % 7 == 0) {
            s.clear();
            model.clear();
        } else if (op < 13 && open.size() < 5) {
            open.push_back({s.begin(), model});
        } else if (op == 13 && !open.empty()) {
            const std::size_t level = gen() % open.size();
            s.commit(open[level].first);
            open.resize(level);
        } else if (!open.empty()) {
            const std::size_t level = gen() % open.size();
            s.rollback(open[level].first);
            model = open[level].second;
            open.resize(level);
        }
        CHECK(s.cells() == model);
        CHECK_EQ(s.journal().depth(), open.size());
        if (open.empty()) CHECK_EQ(s.journal().records(), std::size_t(0));
    }
}

TEST_MAIN

