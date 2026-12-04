#include <atomic>
#include <stdexcept>
#include <thread>
#include <vector>

#include "ledger.hpp"
#include "mini_test.hpp"
#include "striped_map.hpp"

template <class Error, class Fn>
static int throws(Fn fn) {
    try {
        fn();
    } catch (const Error&) {
        return 1;
    } catch (...) {
        return 0;
    }
    return 0;
}

TEST(single_thread_semantics) {
    StripedMap map(4);
    CHECK(map.insert(-1, 5));
    CHECK(map.insert(-1000000007, 6));
    CHECK(map.insert(INT64_MIN, 7));
    CHECK(map.insert(INT64_MAX, 8));
    CHECK(!map.insert(-1, 9));
    CHECK_EQ(map.size(), std::size_t(4));
    CHECK_EQ(map.get(-1).value(), std::int64_t(9));
    CHECK_EQ(map.get(INT64_MIN).value(), std::int64_t(7));
    CHECK(map.erase(-1));
    CHECK(!map.erase(-1));
    CHECK(!map.erase(12345));
    CHECK_EQ(map.size(), std::size_t(3));
    for (int round = 0; round < 3; ++round) {
        for (std::int64_t k = 0; k < 100; ++k) map.insert(k, k);
        CHECK_EQ(map.size(), std::size_t(103));
    }
    for (std::int64_t k = 0; k < 100; k += 2) CHECK(map.erase(k));
    CHECK_EQ(map.size(), std::size_t(53));
    StripedMap one(1);
    CHECK(one.insert(3, 1));
    CHECK(one.insert(4, 2));
    CHECK(one.visit_pair(4, 3, [](std::int64_t& a, std::int64_t& b) { std::swap(a, b); }));
    CHECK_EQ(one.get(3).value(), std::int64_t(2));
}

TEST(snapshot_is_sorted_by_key) {
    StripedMap map(8);
    const std::int64_t keys[] = {40, -3, 17, 8, 0, 1000, -64, 9, 16, 5, 13, 24};
    for (std::int64_t k : keys) map.insert(k, k * 10);
    const auto all = map.snapshot();
    CHECK_EQ(all.size(), std::size_t(12));
    for (std::size_t i = 1; i < all.size(); ++i) CHECK(all[i - 1].first < all[i].first);
    CHECK_EQ(all.front().first, std::int64_t(-64));
    CHECK_EQ(all.back().first, std::int64_t(1000));
    for (const auto& entry : all) CHECK_EQ(entry.second, entry.first * 10);
}

TEST(threads_insert_into_different_stripes) {
    StripedMap map(16);
    std::vector<std::thread> workers;
    for (std::int64_t t = 0; t < 4; ++t) {
        workers.emplace_back([&map, t] {
            // Keys congruent to t modulo 16: no two threads share a stripe.
            for (std::int64_t i = 0; i < 1500; ++i) map.insert(i * 16 + t, i);
            for (std::int64_t i = 0; i < 1500; i += 3) map.erase(i * 16 + t);
        });
    }
    for (std::thread& w : workers) w.join();
    CHECK_EQ(map.size(), std::size_t(4 * 1000));
    CHECK_EQ(map.snapshot().size(), std::size_t(4 * 1000));
    CHECK(!map.get(0).has_value());
    CHECK_EQ(map.get(16 + 3).value(), std::int64_t(1));
}

TEST(size_may_be_read_while_others_write) {
    StripedMap map(16);
    std::atomic<bool> done{false};
    std::thread reader([&] {
        std::size_t last = 0;
        while (!done.load()) last = map.size();
        (void)last;
    });
    std::thread a([&] {
        for (std::int64_t i = 0; i < 2000; ++i) map.insert(2 * i, i);
    });
    std::thread b([&] {
        for (std::int64_t i = 0; i < 2000; ++i) map.insert(2 * i + 1, i);
    });
    a.join();
    b.join();
    done.store(true);
    reader.join();
    CHECK_EQ(map.size(), std::size_t(4000));
}

TEST(readers_and_writers_on_all_operations) {
    StripedMap map(8);
    for (std::int64_t k = 0; k < 64; ++k) map.insert(k, 0);
    std::vector<std::thread> workers;
    for (int t = 0; t < 3; ++t) {
        workers.emplace_back([&map] {
            for (int i = 0; i < 1500; ++i) map.visit(i % 64, [](std::int64_t& v) { ++v; });
        });
    }
    workers.emplace_back([&map] {
        for (int i = 0; i < 300; ++i) {
            std::int64_t sum = 0;
            for (const auto& entry : map.snapshot()) sum += entry.second;
            if (sum < 0) throw std::runtime_error("negative sum");
            (void)map.get(i % 64);
        }
    });
    for (std::thread& w : workers) w.join();
    std::int64_t sum = 0;
    for (const auto& entry : map.snapshot()) sum += entry.second;
    CHECK_EQ(sum, std::int64_t(4500));
}

TEST(pairs_in_both_orders_from_one_thread) {
    StripedMap map(8);
    map.insert(1, 100);
    map.insert(2, 100);
    map.insert(11, 100);
    for (int i = 0; i < 10; ++i) {
        CHECK(map.visit_pair(1, 2, [](std::int64_t& a, std::int64_t& b) {
            --a;
            ++b;
        }));
        CHECK(map.visit_pair(2, 1, [](std::int64_t& a, std::int64_t& b) {
            a -= 2;
            b += 2;
        }));
        CHECK(map.visit_pair(11, 2, [](std::int64_t& a, std::int64_t& b) {
            --a;
            ++b;
        }));
        CHECK(map.visit_pair(1, 11, [](std::int64_t& a, std::int64_t& b) {
            --a;
            ++b;
        }));
    }
    CHECK_EQ(map.get(1).value(), std::int64_t(100));
    CHECK_EQ(map.get(2).value(), std::int64_t(100));
    CHECK_EQ(map.get(11).value(), std::int64_t(100));
    CHECK_EQ(throws<std::invalid_argument>([&] { map.visit_pair(2, 2, [](std::int64_t&, std::int64_t&) {}); }), 1);
    CHECK_EQ(throws<std::invalid_argument>([] { StripedMap bad(0); }), 1);
}

TEST(clear_while_another_thread_writes) {
    StripedMap map(16);
    std::atomic<bool> started{false};
    std::thread writer([&] {
        started.store(true);
        for (std::int64_t i = 0; i < 4000; ++i) map.insert(i * 16 + 3, i);
    });
    while (!started.load()) std::this_thread::yield();
    for (int i = 0; i < 25; ++i) {
        map.clear();
        std::this_thread::yield();
    }
    writer.join();
    CHECK_EQ(map.size(), map.snapshot().size());
    map.clear();
    CHECK_EQ(map.size(), std::size_t(0));
    CHECK(!map.get(3).has_value());
}

TEST(ledger_rules) {
    Ledger ledger(8);
    CHECK(ledger.open(-5, 0));
    CHECK(ledger.open(7, 40));
    CHECK(!ledger.open(7, 0));
    CHECK_EQ(ledger.balance(7).value(), std::int64_t(40));
    CHECK(!ledger.balance(8).has_value());
    CHECK(!ledger.transfer(7, 8, 1));
    CHECK(!ledger.transfer(8, 7, 1));
    CHECK(!ledger.transfer(-5, 7, 1));
    CHECK(ledger.transfer(7, -5, 40));
    CHECK(!ledger.transfer(7, -5, 1));
    CHECK(ledger.transfer(-5, 7, 15));
    CHECK_EQ(ledger.balance(7).value(), std::int64_t(15));
    CHECK_EQ(ledger.balance(-5).value(), std::int64_t(25));
    CHECK_EQ(ledger.total(), std::int64_t(40));
    CHECK_EQ(ledger.stats().completed, std::uint64_t(2));
    CHECK_EQ(ledger.stats().rejected, std::uint64_t(4));
    int n = 0;
    n += throws<std::invalid_argument>([&] { ledger.transfer(7, -5, 0); });
    n += throws<std::invalid_argument>([&] { ledger.transfer(7, -5, -3); });
    n += throws<std::invalid_argument>([&] { ledger.transfer(99, 98, 0); });
    n += throws<std::invalid_argument>([&] { ledger.open(50, -1); });
    n += throws<std::invalid_argument>([] { Ledger bad(0); });
    CHECK_EQ(n, 5);
    CHECK_EQ(ledger.stats().rejected, std::uint64_t(4));
    CHECK(!ledger.balance(50).has_value());
}

TEST(transfer_to_the_same_account_is_refused) {
    Ledger ledger(8);
    ledger.open(1, 10);
    bool result = true;
    CHECK_EQ(throws<std::invalid_argument>([&] { result = ledger.transfer(1, 1, 5); }), 0);
    CHECK(!result);
    CHECK(!ledger.transfer(2, 2, 5));
    CHECK_EQ(ledger.balance(1).value(), std::int64_t(10));
    CHECK_EQ(ledger.stats().rejected, std::uint64_t(2));
    CHECK_EQ(ledger.stats().completed, std::uint64_t(0));
    CHECK_EQ(throws<std::invalid_argument>([&] { ledger.transfer(1, 1, 0); }), 1);
}

TEST(threads_transfer_between_unrelated_accounts) {
    Ledger ledger(16);
    for (std::int64_t t = 0; t < 4; ++t) {
        ledger.open(4 * t, 1000);
        ledger.open(4 * t + 1, 0);
    }
    std::vector<std::thread> workers;
    for (std::int64_t t = 0; t < 4; ++t) {
        workers.emplace_back([&ledger, t] {
            for (int i = 0; i < 1500; ++i) ledger.transfer(4 * t, 4 * t + 1, 1);
        });
    }
    for (std::thread& w : workers) w.join();
    for (std::int64_t t = 0; t < 4; ++t) {
        CHECK_EQ(ledger.balance(4 * t).value(), std::int64_t(0));
        CHECK_EQ(ledger.balance(4 * t + 1).value(), std::int64_t(1000));
    }
    CHECK_EQ(ledger.stats().completed, std::uint64_t(4000));
    CHECK_EQ(ledger.stats().rejected, std::uint64_t(2000));
    CHECK_EQ(ledger.total(), std::int64_t(4000));
}

TEST(statistics_count_every_kind_of_refusal_across_threads) {
    Ledger ledger(16);
    for (std::int64_t a = 0; a < 8; ++a) ledger.open(a, 10);
    std::vector<std::thread> workers;
    for (std::int64_t t = 0; t < 4; ++t) {
        workers.emplace_back([&ledger, t] {
            for (int i = 0; i < 500; ++i) {
                ledger.transfer(100 + t, 2 * t, 1);  // unknown source
                ledger.transfer(2 * t, 2 * t, 1);    // same account
                ledger.transfer(2 * t, 2 * t + 1, 100);  // too much
            }
        });
    }
    for (std::thread& w : workers) w.join();
    CHECK_EQ(ledger.stats().completed, std::uint64_t(0));
    CHECK_EQ(ledger.stats().rejected, std::uint64_t(6000));
    CHECK_EQ(ledger.total(), std::int64_t(80));
}

TEST(money_is_conserved_while_totals_are_read) {
    Ledger ledger(16);
    const std::int64_t accounts = 12;
    for (std::int64_t a = 0; a < accounts; ++a) ledger.open(a, 500);
    std::atomic<bool> done{false};
    std::atomic<int> bad_totals{0};
    std::thread auditor([&] {
        while (!done.load()) {
            if (ledger.total() != accounts * 500) ++bad_totals;
        }
    });
    std::vector<std::thread> workers;
    for (std::int64_t t = 0; t < 3; ++t) {
        workers.emplace_back([&ledger, t, accounts] {
            std::uint64_t s = 77 + static_cast<std::uint64_t>(t);
            for (int i = 0; i < 2000; ++i) {
                s = s * 6364136223846793005ULL + 1442695040888963407ULL;
                const std::int64_t a = static_cast<std::int64_t>((s >> 33) % accounts);
                const std::int64_t b = static_cast<std::int64_t>((s >> 45) % accounts);
                // Always from the lower to the higher account number.
                if (a < b) ledger.transfer(a, b, 1 + static_cast<std::int64_t>(s >> 60));
                if (b < a) ledger.transfer(b, a, 1 + static_cast<std::int64_t>(s >> 60));
            }
        });
    }
    for (std::thread& w : workers) w.join();
    done.store(true);
    auditor.join();
    CHECK_EQ(bad_totals.load(), 0);
    CHECK_EQ(ledger.total(), accounts * 500);
    for (std::int64_t a = 0; a < accounts; ++a) CHECK(ledger.balance(a).value() >= 0);
    const Ledger::Stats s = ledger.stats();
    CHECK(s.completed + s.rejected > 0);
}

TEST_MAIN

