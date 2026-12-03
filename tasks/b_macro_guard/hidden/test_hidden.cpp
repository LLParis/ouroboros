#include "bytes.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "budget.hpp"
#include "pager.hpp"
#include "bytes.hpp"
#include "mini_test.hpp"

long page_after_bytes(long offset);
long std_clamp_after_bytes(long value);
long member_clamp_after_bytes(long value);
long capacity_after_bytes(long bytes);
long end_with_only_bytes();
long round_with_only_bytes(long n);
long blocks_with_only_budget();
long last_page_with_only_pager();

TEST(expressions_as_arguments) {
    const long base = 1;
    CHECK_EQ(KIB(1 + 1), 2048);
    CHECK_EQ(KIB(base + 2), 3072);
    CHECK_EQ(MIB(1 + 1), 2097152);
    CHECK_EQ(ROUND_UP(4000 + 97, 4000 + 96), 8192);
    CHECK_EQ(LESSER(2 + 5, 3 + 3), 6);
    CHECK_EQ(PERCENT(10 + 15, 50 + 50), 25);
}

TEST(results_inside_larger_expressions) {
    CHECK_EQ(8192 / KIB(4), 2);
    CHECK_EQ(MIB(1) / KIB(1), 1024);
    CHECK_EQ(MIB(3) % KIB(1), 0);
    CHECK_EQ(64 / ROUND_UP(10, 8), 4);
    CHECK_EQ(1 + LESSER(4, 9), 5);
    CHECK_EQ(LESSER(4, 9) * 2, 8);
    CHECK_EQ(2 * PERCENT(1, 4), 50);
}

TEST(arguments_are_evaluated_once) {
    int calls = 0;
    auto seven = [&calls] {
        ++calls;
        return 7L;
    };
    CHECK_EQ(LESSER(seven(), 9L), 7L);
    CHECK_EQ(calls, 1);
    CHECK_EQ(LESSER(3L, seven()), 3L);
    CHECK_EQ(calls, 2);
    CHECK_EQ(ROUND_UP(20L, seven()), 21L);
    CHECK_EQ(calls, 3);
    CHECK_EQ(PERCENT(seven(), 28L), 25);
    CHECK_EQ(calls, 4);
    CHECK_EQ(KIB(seven()), 7168);
    CHECK_EQ(calls, 5);
}

TEST(usable_in_constant_expressions) {
    static_assert(KIB(2) == 2048);
    static_assert(MIB(1) / KIB(4) == 256);
    static_assert(ROUND_UP(5, 4) == 8);
    static_assert(LESSER(3, 4) == 3);
    static_assert(PERCENT(1, 2) == 50);
    char buffer[KIB(1)];
    const std::array<int, LESSER(2, 5)> pair = {4, 5};
    CHECK_EQ(sizeof buffer, sizeof(char) * 1024);
    CHECK_EQ(pair.size(), sizeof(int) * 2 / sizeof(int));
}

TEST(percent_stays_within_bounds) {
    CHECK_EQ(PERCENT(300, 200), 100);
    CHECK_EQ(PERCENT(-5, 200), 0);
    CHECK_EQ(PERCENT(199, 200), 99);
    CHECK_EQ(PERCENT(200, 200), 100);
    CHECK_EQ(PERCENT(0, 7), 0);
}

TEST(each_header_works_alone) {
    CHECK_EQ(end_with_only_bytes(), 1048L);
    CHECK_EQ(round_with_only_bytes(1500), 2048L);
    CHECK_EQ(blocks_with_only_budget(), 256L);
    CHECK_EQ(last_page_with_only_pager(), 6L);
}

TEST(other_headers_keep_working_after_bytes) {
    CHECK_EQ(page_after_bytes(KIB(4) * 5 + 17), 5L);
    CHECK_EQ(page_after_bytes(-70000), 0L);
    CHECK_EQ(page_after_bytes(MIB(1)), 15L);
    CHECK_EQ(capacity_after_bytes(1), 4096L);
    const Pager pager(KIB(4), 10);
    CHECK_EQ(pager.page_of(MIB(1)), 9L);
}

TEST(names_of_client_code_are_left_alone) {
    CHECK_EQ(std_clamp_after_bytes(25), 10L);
    CHECK_EQ(member_clamp_after_bytes(9), 5L);
    const int clamp = 3;
    CHECK_EQ(std::clamp(clamp, 5, 8), 5);
}

TEST(budget_counts_blocks) {
    Budget budget(5000);
    CHECK_EQ(budget.capacity(), 8192L);
    CHECK_EQ(budget.free_blocks(), 2L);
    const Extent first = budget.reserve(100);
    CHECK_EQ(end_of(first), 100L);
    CHECK_EQ(budget.free_blocks(), 1L);
    CHECK_EQ(budget.percent_used(), 1);
    const Extent refused = budget.reserve(9000);
    CHECK_EQ(refused.length, 0L);
    CHECK_EQ(refused.offset, 100L);
    CHECK_EQ(budget.used(), 100L);
    budget.reserve(8092);
    CHECK_EQ(budget.free_blocks(), 0L);
    CHECK_EQ(budget.percent_used(), 100);
}

TEST_MAIN
