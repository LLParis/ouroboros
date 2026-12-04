#include <stdexcept>
#include <thread>

#include "ledger.hpp"
#include "mini_test.hpp"
#include "striped_map.hpp"

TEST(insert_get_and_overwrite) {
    StripedMap map(8);
    CHECK(map.insert(1, 10));
    CHECK(map.insert(2, 20));
    CHECK(!map.insert(1, 11));
    CHECK_EQ(map.get(1).value(), std::int64_t(11));
    CHECK_EQ(map.get(2).value(), std::int64_t(20));
    CHECK(!map.get(3).has_value());
    CHECK_EQ(map.size(), std::size_t(2));
}

TEST(erase_reports_whether_the_key_existed) {
    StripedMap map(8);
    map.insert(5, 50);
    CHECK(map.erase(5));
    CHECK(!map.erase(5));
    CHECK(!map.erase(6));
    CHECK_EQ(map.size(), std::size_t(0));
    CHECK(!map.get(5).has_value());
}

TEST(visit_changes_a_value_in_place) {
    StripedMap map(8);
    map.insert(1, 10);
    map.insert(2, 20);
    CHECK(map.visit(1, [](std::int64_t& v) { v += 5; }));
    CHECK(!map.visit(9, [](std::int64_t& v) { v += 5; }));
    CHECK(map.visit_pair(1, 2, [](std::int64_t& a, std::int64_t& b) {
        a -= 3;
        b += 3;
    }));
    CHECK(!map.visit_pair(1, 9, [](std::int64_t&, std::int64_t&) {}));
    CHECK_EQ(map.get(1).value(), std::int64_t(12));
    CHECK_EQ(map.get(2).value(), std::int64_t(23));
}

TEST(snapshot_lists_every_entry) {
    StripedMap map(8);
    for (std::int64_t k = 0; k < 4; ++k) map.insert(k, 100 + k);
    const auto all = map.snapshot();
    CHECK_EQ(all.size(), std::size_t(4));
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK_EQ(all[i].first, std::int64_t(i));
        CHECK_EQ(all[i].second, std::int64_t(100 + i));
    }
    map.clear();
    CHECK_EQ(map.size(), std::size_t(0));
    CHECK(map.snapshot().empty());
}

TEST(one_thread_reads_while_another_inserts) {
    StripedMap map(8);
    std::thread writer([&] {
        for (std::int64_t k = 0; k < 2000; ++k) map.insert(k, k * 2);
    });
    std::int64_t seen = 0;
    for (int round = 0; round < 20; ++round) {
        for (std::int64_t k = 0; k < 2000; k += 7) {
            const auto v = map.get(k);
            if (v.has_value()) {
                CHECK_EQ(v.value(), k * 2);
                ++seen;
            }
        }
    }
    writer.join();
    CHECK(seen >= 0);
    CHECK_EQ(map.size(), std::size_t(2000));
}

TEST(two_threads_visit_the_same_key) {
    StripedMap map(8);
    map.insert(42, 0);
    auto work = [&] {
        for (int i = 0; i < 3000; ++i) map.visit(42, [](std::int64_t& v) { ++v; });
    };
    std::thread a(work), b(work);
    a.join();
    b.join();
    CHECK_EQ(map.get(42).value(), std::int64_t(6000));
}

TEST(ledger_transfers_and_refuses_overdrafts) {
    Ledger ledger(8);
    CHECK(ledger.open(1, 100));
    CHECK(ledger.open(2, 50));
    CHECK(!ledger.open(1, 7));
    CHECK(ledger.transfer(1, 2, 30));
    CHECK_EQ(ledger.balance(1).value(), std::int64_t(70));
    CHECK_EQ(ledger.balance(2).value(), std::int64_t(80));
    CHECK(!ledger.transfer(1, 2, 71));
    CHECK_EQ(ledger.balance(1).value(), std::int64_t(70));
    CHECK_EQ(ledger.balance(2).value(), std::int64_t(80));
    CHECK(ledger.transfer(1, 2, 70));
    CHECK_EQ(ledger.balance(1).value(), std::int64_t(0));
    CHECK_EQ(ledger.total(), std::int64_t(150));
    CHECK_EQ(ledger.stats().completed, std::uint64_t(2));
    CHECK_EQ(ledger.stats().rejected, std::uint64_t(1));
}

TEST(two_threads_move_money_the_same_way) {
    Ledger ledger(8);
    ledger.open(1, 5000);
    ledger.open(2, 0);
    auto work = [&] {
        for (int i = 0; i < 2000; ++i) ledger.transfer(1, 2, 1);
    };
    std::thread a(work), b(work);
    a.join();
    b.join();
    CHECK_EQ(ledger.balance(1).value(), std::int64_t(1000));
    CHECK_EQ(ledger.balance(2).value(), std::int64_t(4000));
    CHECK_EQ(ledger.total(), std::int64_t(5000));
    CHECK_EQ(ledger.stats().completed, std::uint64_t(4000));
}

TEST(rejects_bad_arguments) {
    int n = 0;
    try {
        StripedMap map(0);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        Ledger ledger(4);
        ledger.open(1, -1);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    try {
        Ledger ledger(4);
        ledger.open(1, 10);
        ledger.open(2, 10);
        ledger.transfer(1, 2, 0);
    } catch (const std::invalid_argument&) {
        ++n;
    }
    CHECK_EQ(n, 3);
}

TEST_MAIN

