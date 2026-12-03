#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <stdexcept>
#include <vector>

#include "bit_seq.hpp"
#include "mini_test.hpp"

template <typename F>
static bool range_error(F&& call) {
    try {
        call();
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

static std::optional<std::size_t> pick(const std::vector<bool>& bits, bool kind, std::size_t k) {
    for (std::size_t i = 0; i < bits.size(); ++i) {
        if (bits[i] != kind) continue;
        if (k == 0) return i;
        --k;
    }
    return std::nullopt;
}

TEST(rank_matches_a_scan_at_every_position) {
    for (std::size_t n : {0, 1, 63, 64, 65, 128, 191, 192, 300}) {
        BitSeq s(n);
        std::vector<bool> model(n);
        for (std::size_t i = 0; i < n; ++i) {
            model[i] = (i * i + n) % 5 < 2;
            s.set(i, model[i]);
        }
        std::size_t ones = 0;
        for (std::size_t i = 0; i <= n; ++i) {
            CHECK_EQ(s.rank1(i), ones);
            CHECK_EQ(s.rank0(i), i - ones);
            if (i < n && model[i]) ++ones;
        }
        CHECK_EQ(s.count(), ones);
    }
}

TEST(select_is_the_inverse_of_rank) {
    for (std::size_t n : {1, 64, 65, 129, 256}) {
        BitSeq s(n);
        std::vector<bool> model(n);
        for (std::size_t i = 0; i < n; ++i) {
            model[i] = i % 3 == 1 || i == 63 || i == 64;
            s.set(i, model[i]);
        }
        for (std::size_t k = 0; k <= n + 1; ++k) {
            CHECK(s.select1(k) == pick(model, true, k));
            CHECK(s.select0(k) == pick(model, false, k));
        }
    }
}

TEST(zero_bits_past_the_end_do_not_exist) {
    BitSeq a(70);
    for (std::size_t i = 0; i < 70; ++i) a.set(i, true);
    CHECK(!a.select0(0).has_value());
    CHECK_EQ(a.rank0(70), std::size_t(0));
    BitSeq b(5);
    CHECK_EQ(*b.select0(4), std::size_t(4));
    CHECK(!b.select0(5).has_value());
    CHECK(!b.select0(40).has_value());
    BitSeq c(64);
    CHECK_EQ(*c.select0(63), std::size_t(63));
    CHECK(!c.select0(64).has_value());
}

TEST(flip_all_stays_inside_the_sequence) {
    BitSeq s(70);
    s.flip_all();
    CHECK_EQ(s.count(), std::size_t(70));
    CHECK_EQ(s.rank1(70), std::size_t(70));
    CHECK(!s.select0(0).has_value());
    s.push_back(false);
    CHECK(!s.get(70));
    CHECK_EQ(s.count(), std::size_t(70));
    s.resize(200);
    CHECK_EQ(s.count(), std::size_t(70));
    s.flip_all();
    CHECK_EQ(s.count(), std::size_t(130));
    CHECK_EQ(*s.select1(0), std::size_t(70));
}

TEST(bits_dropped_by_resize_do_not_come_back) {
    BitSeq s;
    for (int i = 0; i < 130; ++i) s.push_back(true);
    s.resize(65);
    CHECK_EQ(s.count(), std::size_t(65));
    s.resize(130);
    CHECK_EQ(s.count(), std::size_t(65));
    CHECK(!s.get(65));
    CHECK(!s.get(129));
    CHECK_EQ(s.rank1(130), std::size_t(65));
    s.resize(3);
    s.push_back(false);
    CHECK(!s.get(3));
    CHECK_EQ(s.count(), std::size_t(3));
    s.resize(0);
    CHECK_EQ(s.count(), std::size_t(0));
    s.push_back(true);
    s.resize(64);
    CHECK_EQ(s.count(), std::size_t(1));
    CHECK_EQ(*s.select0(0), std::size_t(1));
}

TEST(bad_indexes_throw_and_change_nothing) {
    BitSeq s(10);
    s.set(4, true);
    CHECK(range_error([&] { s.get(10); }));
    CHECK(range_error([&] { s.set(10, true); }));
    CHECK(range_error([&] { s.set(SIZE_MAX, true); }));
    CHECK(range_error([&] { s.rank1(11); }));
    CHECK(range_error([&] { s.rank0(11); }));
    CHECK(!range_error([&] { s.rank1(10); }));
    CHECK_EQ(s.count(), std::size_t(1));
    CHECK_EQ(s.size(), std::size_t(10));
    s.push_back(false);
    CHECK(!s.get(10));
    BitSeq full(64);
    CHECK(range_error([&] { full.get(64); }));
    CHECK(range_error([&] { full.set(64, true); }));
    BitSeq empty;
    CHECK(range_error([&] { empty.get(0); }));
    CHECK(range_error([&] { empty.rank1(1); }));
}

TEST(growth_keeps_every_bit) {
    BitSeq s;
    for (std::size_t i = 0; i < 5000; ++i) s.push_back(i * i % 7 < 3);
    std::size_t ones = 0;
    for (std::size_t i = 0; i < 5000; ++i) {
        CHECK_EQ(s.get(i), i * i % 7 < 3);
        ones += i * i % 7 < 3;
    }
    CHECK_EQ(s.count(), ones);
    CHECK_EQ(s.rank1(5000), ones);
}

TEST(an_empty_sequence_answers_everything) {
    BitSeq s;
    CHECK_EQ(s.size(), std::size_t(0));
    CHECK_EQ(s.count(), std::size_t(0));
    CHECK_EQ(s.rank1(0), std::size_t(0));
    CHECK_EQ(s.rank0(0), std::size_t(0));
    CHECK(!s.select1(0).has_value());
    CHECK(!s.select0(0).has_value());
    s.flip_all();
    s.resize(0);
    CHECK_EQ(s.count(), std::size_t(0));
    BitSeq zero(0);
    zero.push_back(true);
    CHECK_EQ(*zero.select1(0), std::size_t(0));
}

TEST(random_edits_agree_with_a_bool_vector) {
    std::mt19937 gen(5);
    for (int round = 0; round < 6; ++round) {
        BitSeq s;
        std::vector<bool> model;
        for (int step = 0; step < 1500; ++step) {
            unsigned op = gen() % 10;
            if (op < 4) {
                bool b = gen() % 2 == 0;
                s.push_back(b);
                model.push_back(b);
            } else if (op < 6 && !model.empty()) {
                std::size_t i = gen() % model.size();
                bool b = gen() % 2 == 0;
                s.set(i, b);
                model[i] = b;
            } else if (op == 6) {
                std::size_t n = gen() % 200;
                s.resize(n);
                model.resize(n, false);
            } else if (op == 7 && step % 3 == 0) {
                s.flip_all();
                model.flip();
            }
            CHECK_EQ(s.size(), model.size());
            std::size_t i = gen() % (model.size() + 1);
            std::size_t before = 0, total = 0;
            for (std::size_t j = 0; j < model.size(); ++j) {
                total += model[j];
                if (j < i) before += model[j];
            }
            CHECK_EQ(s.count(), total);
            CHECK_EQ(s.rank1(i), before);
            CHECK_EQ(s.rank0(i), i - before);
            std::size_t k = gen() % (model.size() + 2);
            CHECK(s.select1(k) == pick(model, true, k));
            CHECK(s.select0(k) == pick(model, false, k));
            if (i < model.size()) CHECK_EQ(s.get(i), bool(model[i]));
        }
    }
}

TEST_MAIN
