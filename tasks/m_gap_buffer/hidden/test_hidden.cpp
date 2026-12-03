#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

#include "gap_buffer.hpp"
#include "mini_test.hpp"

static bool at_throws(const GapBuffer& g, std::size_t i) {
    try {
        g.at(i);
    } catch (const std::out_of_range&) {
        return true;
    }
    return false;
}

TEST(one_large_insert_into_a_small_buffer) {
    GapBuffer g(8);
    std::string big(1000, 'q');
    big.front() = '<';
    big.back() = '>';
    g.insert(big);
    CHECK_EQ(g.size(), std::size_t(1000));
    CHECK(g.capacity() >= g.size());
    CHECK_EQ(g.text(), big);
    GapBuffer h(2);
    h.insert("ab");
    h.move_to(1);
    const std::string middle(300, 'm');
    h.insert(middle);
    CHECK_EQ(h.text(), "a" + middle + "b");
    CHECK_EQ(h.cursor(), std::size_t(301));
}

TEST(a_buffer_may_start_with_no_capacity) {
    GapBuffer g(0);
    CHECK_EQ(g.size(), std::size_t(0));
    CHECK_EQ(g.text(), std::string());
    g.move_to(5);
    CHECK_EQ(g.cursor(), std::size_t(0));
    CHECK_EQ(g.erase_before(1), std::size_t(0));
    CHECK_EQ(g.erase_after(1), std::size_t(0));
    g.insert("x");
    g.insert("yz");
    g.move_to(0);
    g.insert("w");
    CHECK_EQ(g.text(), std::string("wxyz"));
    CHECK(g.capacity() >= g.size());
}

TEST(cursor_moves_clamp_to_the_ends) {
    GapBuffer g;
    g.insert("hello");
    g.move_to(0);
    g.move_to(99);
    CHECK_EQ(g.cursor(), std::size_t(5));
    g.move_by(-99);
    CHECK_EQ(g.cursor(), std::size_t(0));
    g.move_by(99);
    CHECK_EQ(g.cursor(), std::size_t(5));
    g.move_by(-2);
    CHECK_EQ(g.cursor(), std::size_t(3));
    g.move_to(SIZE_MAX);
    CHECK_EQ(g.cursor(), std::size_t(5));
    g.move_by(PTRDIFF_MIN);
    CHECK_EQ(g.cursor(), std::size_t(0));
    g.move_by(PTRDIFF_MAX);
    CHECK_EQ(g.cursor(), std::size_t(5));
    CHECK_EQ(g.text(), std::string("hello"));
    CHECK_EQ(g.size(), std::size_t(5));
}

TEST(at_reads_on_both_sides_of_the_gap) {
    const std::string s = "abcdefgh";
    GapBuffer g(32);
    g.insert(s);
    for (std::size_t cursor : {8, 3, 0, 5, 1}) {
        g.move_to(cursor);
        for (std::size_t i = 0; i < s.size(); ++i) CHECK(g.at(i) == s[i]);
        CHECK(at_throws(g, 8));
        CHECK(at_throws(g, SIZE_MAX));
    }
    GapBuffer empty;
    CHECK(at_throws(empty, 0));
}

TEST(erase_calls_report_what_they_removed) {
    GapBuffer g;
    g.insert("abcdef");
    g.move_to(0);
    CHECK_EQ(g.erase_before(5), std::size_t(0));
    g.move_to(6);
    CHECK_EQ(g.erase_after(5), std::size_t(0));
    g.move_to(2);
    CHECK_EQ(g.erase_after(SIZE_MAX), std::size_t(4));
    CHECK_EQ(g.text(), std::string("ab"));
    CHECK_EQ(g.size(), std::size_t(2));
    CHECK_EQ(g.erase_before(SIZE_MAX), std::size_t(2));
    CHECK_EQ(g.size(), std::size_t(0));
    g.insert("new");
    CHECK_EQ(g.text(), std::string("new"));
    CHECK_EQ(g.cursor(), std::size_t(3));
}

TEST(jumps_with_a_small_gap_keep_the_text) {
    const std::string s = "abcdefghijkl";
    for (std::size_t cap : {12, 13, 14, 20}) {
        GapBuffer g(cap);
        g.insert(s);
        for (std::size_t target : {0, 12, 5, 1, 11, 3, 9, 2, 12, 6, 0}) {
            g.move_to(target);
            CHECK_EQ(g.cursor(), target);
            CHECK_EQ(g.text(), s);
        }
        g.move_to(7);
        g.insert("+");
        g.move_to(1);
        CHECK_EQ(g.text(), std::string("abcdefg+hijkl"));
    }
}

TEST(zero_bytes_and_empty_inserts) {
    GapBuffer g;
    g.insert(std::string_view("a\0b", 3));
    CHECK_EQ(g.size(), std::size_t(3));
    CHECK(g.at(1) == '\0');
    CHECK(g.text() == std::string("a\0b", 3));
    g.insert(std::string_view());
    g.insert("");
    CHECK_EQ(g.size(), std::size_t(3));
    CHECK_EQ(g.cursor(), std::size_t(3));
}

TEST(random_edits_match_a_string_model) {
    std::mt19937 gen(31337);
    for (std::size_t cap : {0, 1, 3, 16}) {
        GapBuffer g(cap);
        std::string model;
        std::size_t cur = 0;
        for (int step = 0; step < 2500; ++step) {
            unsigned op = gen() % 12;
            if (op < 4) {
                std::size_t len = gen() % 20 == 0 ? 150 + gen() % 100 : gen() % 9;
                std::string piece;
                for (std::size_t i = 0; i < len; ++i) piece += static_cast<char>('a' + gen() % 26);
                g.insert(piece);
                model.insert(cur, piece);
                cur += len;
            } else if (op < 6) {
                std::size_t pos = gen() % (model.size() + 4);
                g.move_to(pos);
                cur = std::min(pos, model.size());
            } else if (op < 8) {
                std::ptrdiff_t d = static_cast<std::ptrdiff_t>(gen() % 41) - 20;
                g.move_by(d);
                if (d < 0) cur -= std::min(cur, static_cast<std::size_t>(-d));
                else cur += std::min(model.size() - cur, static_cast<std::size_t>(d));
            } else if (op < 10) {
                std::size_t n = gen() % 12;
                std::size_t real = std::min(n, cur);
                CHECK_EQ(g.erase_before(n), real);
                model.erase(cur - real, real);
                cur -= real;
            } else {
                std::size_t n = gen() % 12 == 0 ? 500 : gen() % 12;
                std::size_t real = std::min(n, model.size() - cur);
                CHECK_EQ(g.erase_after(n), real);
                model.erase(cur, real);
            }
            CHECK_EQ(g.size(), model.size());
            CHECK_EQ(g.cursor(), cur);
            CHECK(g.capacity() >= g.size());
            if (!model.empty()) {
                std::size_t i = gen() % model.size();
                CHECK(g.at(i) == model[i]);
            }
            if (step % 5 == 0) CHECK(g.text() == model);
        }
        CHECK(g.text() == model);
    }
}

TEST_MAIN
