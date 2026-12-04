#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "cell_store.hpp"
#include "mini_test.hpp"
#include "txn.hpp"

using Cells = std::vector<std::string>;

static std::string text(int i) { return "cell text long enough to live on the heap " + std::to_string(i); }

static CellStore filled(int n) {
    CellStore s;
    for (int i = 0; i < n; ++i) s.push_back(text(i));
    return s;
}

TEST(cells_can_be_edited_without_a_transaction) {
    CellStore s = filled(3);
    s.set(1, "changed");
    s.insert(0, "front");
    s.erase(3);
    CHECK(s.cells() == (Cells{"front", text(0), "changed"}));
    CHECK_EQ(s.journal().records(), std::size_t(0));
    CHECK_EQ(s.get(1), text(0));
}

TEST(rollback_restores_an_overwritten_cell) {
    CellStore s = filled(3);
    Savepoint sp = s.begin();
    s.set(1, "temporary");
    s.set(2, "also temporary");
    CHECK_EQ(s.journal().records(), std::size_t(2));
    s.rollback(sp);
    CHECK(s.cells() == (Cells{text(0), text(1), text(2)}));
    CHECK_EQ(s.journal().depth(), std::size_t(0));
}

TEST(commit_keeps_the_changes) {
    CellStore s = filled(2);
    Savepoint sp = s.begin();
    s.set(0, "kept");
    s.push_back("new");
    s.commit(sp);
    CHECK(s.cells() == (Cells{"kept", text(1), "new"}));
    CHECK_EQ(s.journal().records(), std::size_t(0));
}

TEST(rollback_restores_inserted_and_erased_cells) {
    CellStore s = filled(4);
    Savepoint sp = s.begin();
    s.erase(1);
    s.insert(0, "a");
    s.insert(2, "b");
    s.erase(4);
    CHECK(s.cells() == (Cells{"a", text(0), "b", text(2)}));
    s.rollback(sp);
    CHECK(s.cells() == (Cells{text(0), text(1), text(2), text(3)}));
}

TEST(a_guard_rolls_back_when_its_scope_ends) {
    CellStore s = filled(2);
    {
        Transaction t(s);
        s.set(0, "scratch");
        CHECK(t.active());
    }
    CHECK_EQ(s.get(0), text(0));
    try {
        Transaction t(s);
        s.erase(0);
        throw std::runtime_error("abandon");
    } catch (const std::runtime_error&) {
    }
    CHECK_EQ(s.size(), std::size_t(2));
    {
        Transaction t(s);
        s.set(1, "final");
        t.commit();
        CHECK(!t.active());
    }
    CHECK_EQ(s.get(1), std::string("final"));
}

TEST(convenience_edits_are_undone_too) {
    CellStore s;
    for (const char* word : {"red", "green", "blue", "grey"}) s.push_back(word);
    s.move_cell(3, 0);
    CHECK_EQ(s.join(","), std::string("grey,red,green,blue"));
    s.move_cell(0, 2);
    CHECK_EQ(s.join(","), std::string("red,green,grey,blue"));
    Savepoint sp = s.begin();
    s.append_to(1, "ish");
    CHECK_EQ(s.find("greenish"), std::size_t(1));
    CHECK_EQ(s.find("green"), std::size_t(4));
    s.rollback(sp);
    CHECK_EQ(s.join(" "), std::string("red green grey blue"));
    s.assign({"one", "two"});
    CHECK_EQ(s.join("+"), std::string("one+two"));
}

TEST(rollback_after_the_store_has_grown) {
    CellStore s = filled(3);
    Savepoint sp = s.begin();
    s.set(1, "temporary");
    for (int i = 0; i < 100; ++i) s.push_back(text(100 + i));
    s.rollback(sp);
    CHECK(s.cells() == (Cells{text(0), text(1), text(2)}));
}

TEST(a_rollback_leaves_no_records_behind) {
    CellStore s = filled(3);
    Savepoint outer = s.begin();
    s.push_back("outer");
    Savepoint inner = s.begin();
    s.erase(0);
    s.rollback(inner);
    CHECK_EQ(s.journal().records(), std::size_t(1));
    CHECK_EQ(s.journal().depth(), std::size_t(1));
    s.rollback(outer);
    CHECK(s.cells() == (Cells{text(0), text(1), text(2)}));
    CHECK_EQ(s.journal().records(), std::size_t(0));
}

TEST(a_guard_can_be_moved) {
    CellStore s = filled(2);
    {
        Transaction first(s);
        s.set(0, "moved along");
        Transaction second(std::move(first));
        CHECK(second.active());
        CHECK(!first.active());
        second.commit();
    }
    CHECK_EQ(s.get(0), std::string("moved along"));
    CHECK_EQ(s.journal().depth(), std::size_t(0));
}

TEST_MAIN

