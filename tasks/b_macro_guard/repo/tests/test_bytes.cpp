#include <string>

#include "mini_test.hpp"
#include "pager.hpp"
#include "budget.hpp"
#include "bytes.hpp"

TEST(sizes_in_bytes) {
    CHECK_EQ(KIB(4), 4096);
    CHECK_EQ(MIB(2), 2097152);
}

TEST(round_up_to_step) {
    CHECK_EQ(ROUND_UP(5000, 4096), 8192);
    CHECK_EQ(ROUND_UP(8192, 4096), 8192);
    CHECK_EQ(ROUND_UP(0, 16), 0);
}

TEST(lesser_and_percent) {
    CHECK_EQ(LESSER(3, 9), 3);
    CHECK_EQ(LESSER(9, 3), 3);
    CHECK_EQ(PERCENT(50, 200), 25);
    CHECK_EQ(PERCENT(1, 3), 33);
}

TEST(extent_end) {
    const Extent extent{100, 24};
    CHECK_EQ(end_of(extent), 124L);
}

TEST(budget_reserves_in_order) {
    Budget budget(5000);
    CHECK_EQ(budget.capacity(), 8192L);
    const Extent first = budget.reserve(100);
    const Extent second = budget.reserve(50);
    CHECK_EQ(first.offset, 0L);
    CHECK_EQ(first.length, 100L);
    CHECK_EQ(second.offset, 100L);
    CHECK_EQ(budget.used(), 150L);
}

TEST(budget_blocks_and_percent) {
    Budget budget(MIB(1));
    CHECK_EQ(budget.free_blocks(), 256L);
    budget.reserve(KIB(4));
    CHECK_EQ(budget.free_blocks(), 255L);
    budget.reserve(KIB(508));
    CHECK_EQ(budget.percent_used(), 50);
}

TEST(pager_pages) {
    const Pager pager(4096, 10);
    CHECK_EQ(pager.page_of(0), 0L);
    CHECK_EQ(pager.page_of(4096 * 3 + 1), 3L);
    CHECK_EQ(pager.page_of(999999), 9L);
    CHECK_EQ(pager.page_of(-8000), 0L);
    CHECK_EQ(pager.start_of(2), 8192L);
}

TEST_MAIN
