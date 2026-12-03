#include <string>
#include <vector>

#include "history.hpp"
#include "mini_test.hpp"

using Strings = std::vector<std::string>;

static std::string cmd(int i) { return "a-command-line-long-enough-for-the-heap-" + std::to_string(i); }

TEST(fifo_order) {
    Ring<std::string> r(4, FullPolicy::Reject);
    for (int i = 0; i < 4; ++i) CHECK(r.push_back(cmd(i)));
    CHECK(!r.push_back(cmd(9)));
    CHECK(*r.pop_front() == cmd(0));
    CHECK(r.push_back(cmd(4)));
    CHECK(r.to_vector() == (Strings{cmd(1), cmd(2), cmd(3), cmd(4)}));
}

TEST(overwrite_drops_oldest) {
    History h(4);
    for (int i = 0; i < 6; ++i) h.add(cmd(i));
    CHECK(h.recent(9) == (Strings{cmd(5), cmd(4), cmd(3), cmd(2)}));
    CHECK_EQ(h.dropped(), std::size_t(2));
}

TEST(restore_with_room_capacity_four) {
    History h(4);
    h.add(cmd(1));
    h.restore_oldest(cmd(0));
    h.restore_oldest(cmd(-1));
    CHECK(h.recent(9) == (Strings{cmd(1), cmd(0), cmd(-1)}));
}

TEST(restore_with_room_capacity_three) {
    History h(3);
    h.restore_oldest(cmd(2));
    h.restore_oldest(cmd(1));
    h.restore_oldest(cmd(0));
    CHECK(h.recent(9) == (Strings{cmd(2), cmd(1), cmd(0)}));
}

TEST(undo_on_full_history) {
    History h(3);
    for (int i = 0; i < 3; ++i) h.add(cmd(i));
    CHECK(h.undo() == cmd(2));
    h.add(cmd(3));
    CHECK(h.recent(9) == (Strings{cmd(3), cmd(1), cmd(0)}));
}

TEST(restore_on_full_history_discards_newest) {
    History h(3);
    for (int i = 1; i < 4; ++i) h.add(cmd(i));
    h.restore_oldest(cmd(0));
    CHECK(h.recent(9) == (Strings{cmd(2), cmd(1), cmd(0)}));
    CHECK_EQ(h.dropped(), std::size_t(1));
}

TEST(snapshot_after_entries_fell_off) {
    History h(3);
    for (int i = 0; i < 5; ++i) h.add(cmd(i));
    Ring<std::string> snap = h.snapshot();
    CHECK(snap.to_vector() == (Strings{cmd(2), cmd(3), cmd(4)}));
    h.add(cmd(5));
    CHECK(snap.to_vector() == (Strings{cmd(2), cmd(3), cmd(4)}));
}

TEST_MAIN

