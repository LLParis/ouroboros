#include <string>
#include <vector>

#include "mini_test.hpp"
#include "slot_map.hpp"

TEST(inserted_values_are_found) {
    SlotMap m;
    Handle a = m.insert("alpha"), b = m.insert("bravo"), c = m.insert("charlie");
    CHECK(*m.get(a) == "alpha");
    CHECK(*m.get(b) == "bravo");
    CHECK(*m.get(c) == "charlie");
    CHECK_EQ(m.size(), std::size_t(3));
    CHECK_EQ(m.slot_count(), std::size_t(3));
}

TEST(erase_ends_a_handle) {
    SlotMap m;
    Handle a = m.insert("alpha"), b = m.insert("bravo");
    CHECK(m.erase(a));
    CHECK(m.get(a) == nullptr);
    CHECK(!m.alive(a));
    CHECK(m.alive(b));
    CHECK_EQ(m.size(), std::size_t(1));
    CHECK(!m.erase(a));
    CHECK_EQ(m.size(), std::size_t(1));
}

TEST(an_erased_slot_is_reused) {
    SlotMap m;
    Handle a = m.insert("alpha"), b = m.insert("bravo"), c = m.insert("charlie");
    CHECK(m.erase(b));
    Handle d = m.insert("delta");
    CHECK_EQ(d.index, b.index);
    CHECK_EQ(m.slot_count(), std::size_t(3));
    CHECK(*m.get(d) == "delta");
    CHECK(*m.get(a) == "alpha");
    CHECK(*m.get(c) == "charlie");
}

TEST(values_can_be_changed_in_place) {
    SlotMap m;
    Handle h = m.insert("before");
    *m.get(h) = "after";
    const SlotMap& view = m;
    CHECK(*view.get(h) == "after");
}

TEST(grows_past_the_first_slots) {
    SlotMap m;
    std::vector<Handle> all;
    for (int i = 0; i < 100; ++i) all.push_back(m.insert("item-" + std::to_string(i)));
    for (int i = 0; i < 100; ++i) CHECK(*m.get(all[i]) == "item-" + std::to_string(i));
    CHECK_EQ(m.size(), std::size_t(100));
    CHECK_EQ(m.slot_count(), std::size_t(100));
}

TEST(handles_lists_the_live_elements) {
    SlotMap m;
    Handle a = m.insert("a"), b = m.insert("b"), c = m.insert("c"), d = m.insert("d");
    CHECK(m.erase(d));
    CHECK(m.handles() == (std::vector<Handle>{a, b, c}));
}

TEST(a_stale_handle_stays_dead_after_reuse) {
    SlotMap m;
    Handle first = m.insert("first");
    CHECK(m.erase(first));
    Handle second = m.insert("second");
    CHECK(!(first == second));
    CHECK(m.get(first) == nullptr);
    CHECK(!m.erase(first));
    CHECK(*m.get(second) == "second");
    CHECK_EQ(m.size(), std::size_t(1));
}

TEST_MAIN

