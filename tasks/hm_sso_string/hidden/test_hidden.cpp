#include <cstdint>
#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "line_table.hpp"
#include "mini_test.hpp"
#include "sso_text.hpp"

static std::string filler(std::size_t n, char first = 'a') {
    std::string s(n, ' ');
    for (std::size_t i = 0; i < n; ++i) s[i] = static_cast<char>(first + i % 23);
    return s;
}

static std::string str(const SsoText& t) { return std::string(t.view()); }

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

static bool well_formed(const SsoText& t) {
    return t.c_str()[t.size()] == '\0' && t.capacity() >= t.size() && t.capacity() >= SsoText::kInline &&
           t.is_inline() == (t.capacity() == SsoText::kInline);
}

TEST(a_text_can_be_its_own_argument) {
    for (std::size_t n : {3, 15, 16, 40}) {
        const std::string base = filler(n);
        SsoText a(base);
        a.append(a.view());
        CHECK_EQ(str(a), base + base);
        SsoText b(base);
        b.append(b.view().substr(1));
        b.append(b.view().substr(2, 5));
        std::string want = base + base.substr(1);
        want += want.substr(2, 5);
        CHECK_EQ(str(b), want);
        SsoText c(base);
        c.insert(1, c.view());
        CHECK_EQ(str(c), base.substr(0, 1) + base + base.substr(1));
        SsoText d(base + base);
        d.assign(d.view().substr(n - 1, n));
        CHECK_EQ(str(d), (base + base).substr(n - 1, n));
        SsoText& same = d;
        d = same;
        CHECK_EQ(str(d), (base + base).substr(n - 1, n));
        CHECK(well_formed(a) && well_formed(b) && well_formed(c) && well_formed(d));
    }
}

TEST(texts_survive_being_moved_around) {
    std::vector<SsoText> all;
    for (std::size_t i = 0; i < 100; ++i) all.emplace_back(filler(i % 40));
    for (std::size_t i = 0; i < 100; ++i) CHECK_EQ(str(all[i]), filler(i % 40));
    SsoText heap(filler(30)), small(filler(7));
    SsoText a(std::move(heap)), b(std::move(small));
    CHECK_EQ(str(a), filler(30));
    CHECK_EQ(str(b), filler(7));
    for (const SsoText* gone : {&heap, &small}) {
        CHECK(gone->empty());
        CHECK(gone->is_inline());
        CHECK_EQ(std::strlen(gone->c_str()), std::size_t(0));
    }
    heap.append(filler(20));
    CHECK_EQ(str(heap), filler(20));
    SsoText c(filler(50));
    c = std::move(a);
    CHECK_EQ(str(c), filler(30));
    CHECK(a.empty() && a.is_inline());
    c = std::move(b);
    CHECK_EQ(str(c), filler(7));
    CHECK(c.is_inline());
}

TEST(split_works_in_tables_of_every_size) {
    for (std::size_t lines = 1; lines <= 9; ++lines) {
        for (std::size_t target = 0; target < lines; ++target) {
            std::string text;
            std::vector<std::string> model;
            for (std::size_t i = 0; i < lines; ++i) {
                model.push_back(filler(20 + i, static_cast<char>('A' + i)));
                text += (i ? "\n" : "") + model.back();
            }
            LineTable t(text);
            t.split(target, 7);
            const std::string whole = model[target];
            model[target] = whole.substr(0, 7);
            model.insert(model.begin() + static_cast<std::ptrdiff_t>(target) + 1, whole.substr(7));
            CHECK_EQ(t.line_count(), model.size());
            for (std::size_t i = 0; i < model.size(); ++i) CHECK_EQ(std::string(t.line(i)), model[i]);
        }
    }
    LineTable edge("abc");
    edge.split(0, 3);
    edge.split(0, 0);
    CHECK_EQ(edge.text(), std::string("\nabc\n"));
}

TEST(shrink_to_fit_gives_small_texts_back_to_the_object) {
    SsoText a(filler(60));
    a.erase(5);
    CHECK_EQ(a.capacity(), std::size_t(60));
    a.shrink_to_fit();
    CHECK(a.is_inline());
    CHECK_EQ(a.capacity(), std::size_t(15));
    CHECK_EQ(str(a), filler(5));
    CHECK(well_formed(a));
    SsoText b(filler(40));
    b.reserve(200);
    b.shrink_to_fit();
    CHECK_EQ(b.capacity(), std::size_t(40));
    b.erase(15);
    b.shrink_to_fit();
    CHECK(b.is_inline());
    CHECK_EQ(str(b), filler(15));
    b.clear();
    b.shrink_to_fit();
    CHECK(b.is_inline() && b.empty());
    SsoText c(filler(16));
    c.clear();
    CHECK_EQ(c.capacity(), std::size_t(16));
    c.shrink_to_fit();
    CHECK(c.is_inline());
}

TEST(repeat_and_the_size_limit) {
    SsoText a("abcdef");
    a.repeat(3);
    CHECK_EQ(str(a), std::string("abcdefabcdefabcdef"));
    CHECK_EQ(a.capacity(), std::size_t(30));
    a.repeat(1);
    CHECK_EQ(a.size(), std::size_t(18));
    SsoText b(filler(16));
    for (std::size_t count : {SIZE_MAX, SIZE_MAX / 16 + 2, SIZE_MAX / 2, SsoText::kMaxSize / 16 + 1}) {
        CHECK(throws<std::length_error>([&] { b.repeat(count); }));
        CHECK_EQ(str(b), filler(16));
        CHECK_EQ(b.capacity(), std::size_t(16));
    }
    CHECK(throws<std::length_error>([&] { b.reserve(SsoText::kMaxSize + 1); }));
    CHECK(throws<std::length_error>([&] { b.reserve(SIZE_MAX); }));
    CHECK_EQ(b.capacity(), std::size_t(16));
    b.repeat(0);
    CHECK(b.empty());
    CHECK_EQ(b.capacity(), std::size_t(16));
    b.repeat(SIZE_MAX);
    CHECK(b.empty());
}

TEST(moving_a_text_into_itself_changes_nothing) {
    SsoText heap(filler(33)), small(filler(9));
    SsoText& h = heap;
    SsoText& s = small;
    heap = std::move(h);
    small = std::move(s);
    CHECK_EQ(str(heap), filler(33));
    CHECK_EQ(heap.capacity(), std::size_t(33));
    CHECK_EQ(str(small), filler(9));
    CHECK(well_formed(heap) && well_formed(small));
}

TEST(compare_treats_bytes_as_unsigned) {
    SsoText a("a\x80"), z("az"), hi("\xff");
    CHECK_EQ(z.compare(a.view()), -1);
    CHECK_EQ(a.compare(z.view()), 1);
    CHECK_EQ(hi.compare("zzzz"), 1);
    CHECK_EQ(SsoText("abc").compare("abcd"), -1);
    CHECK_EQ(SsoText("").compare(""), 0);
    SsoText n1(std::string_view("a\0b", 3)), n2(std::string_view("a\0c", 3)), n3(std::string_view("a\0b", 3));
    CHECK(!(n1 == n2));
    CHECK(n1 == n3);
    CHECK_EQ(n1.compare(n2.view()), -1);
    CHECK_EQ(n1.size(), std::size_t(3));
    CHECK_EQ(n1.compare("a"), 1);
}

TEST(the_terminator_follows_every_edit) {
    SsoText a(filler(30));
    a.erase(10, 5);
    CHECK_EQ(std::strlen(a.c_str()), std::size_t(25));
    a.erase(20);
    CHECK_EQ(std::strlen(a.c_str()), std::size_t(20));
    a.erase(0, 3);
    CHECK_EQ(std::string(a.c_str()), filler(30).substr(3, 7) + filler(30).substr(15, 10));
    a.assign("xy");
    CHECK_EQ(std::strlen(a.c_str()), std::size_t(2));
    a.insert(1, "--");
    CHECK_EQ(std::string(a.c_str()), std::string("x--y"));
    a.clear();
    CHECK_EQ(std::strlen(a.c_str()), std::size_t(0));
    SsoText b("0123456789");
    b.erase(4, 2);
    CHECK_EQ(std::string(b.c_str()), std::string("01236789"));
    b.erase(8);
    b.erase(0, 100);
    CHECK_EQ(std::strlen(b.c_str()), std::size_t(0));
}

TEST(newlines_decide_the_number_of_lines) {
    CHECK_EQ(LineTable("").line_count(), std::size_t(1));
    CHECK_EQ(LineTable("a\n").line_count(), std::size_t(2));
    CHECK_EQ(LineTable("\n\n").line_count(), std::size_t(3));
    CHECK_EQ(LineTable("\na").line_count(), std::size_t(2));
    LineTable t("one\n\ntwo\n");
    CHECK_EQ(t.line_count(), std::size_t(4));
    CHECK(t.line(1).empty());
    CHECK(t.line(3).empty());
    for (const char* text : {"", "\n", "a\n", "a\n\nb", "\n\n\n", "x\ny\n"}) CHECK_EQ(LineTable(text).text(), std::string(text));
}

TEST(capacity_changes_only_as_stated) {
    SsoText a(filler(20));
    a.reserve(10);
    CHECK_EQ(a.capacity(), std::size_t(20));
    a.reserve(50);
    CHECK_EQ(a.capacity(), std::size_t(50));
    a.assign(filler(45));
    CHECK_EQ(a.capacity(), std::size_t(50));
    a.assign(filler(51));
    CHECK_EQ(a.capacity(), std::size_t(51));
    a.clear();
    CHECK_EQ(a.capacity(), std::size_t(51));
    a.insert(0, filler(52));
    CHECK_EQ(a.capacity(), std::size_t(102));
    SsoText b;
    b.reserve(15);
    CHECK(b.is_inline());
    b.reserve(16);
    CHECK_EQ(b.capacity(), std::size_t(16));
    SsoText c(filler(15));
    CHECK(c.is_inline());
    c.append("x");
    CHECK_EQ(c.capacity(), std::size_t(30));
    SsoText d(filler(5));
    d.append(filler(40));
    CHECK_EQ(d.capacity(), std::size_t(45));
}

TEST(bad_positions_throw_and_change_nothing) {
    SsoText a("abcdef");
    CHECK(throws<std::out_of_range>([&] { a.insert(7, "x"); }));
    CHECK(throws<std::out_of_range>([&] { a.erase(7); }));
    a.erase(6);
    a.insert(6, "g");
    CHECK_EQ(str(a), std::string("abcdefg"));
    LineTable t("first line of the table\nsecond line of the table");
    CHECK(throws<std::out_of_range>([&] { t.line(2); }));
    CHECK(throws<std::out_of_range>([&] { t.join(1); }));
    CHECK(throws<std::out_of_range>([&] { t.join(SIZE_MAX); }));
    CHECK(throws<std::out_of_range>([&] { t.split(0, 24); }));
    CHECK(throws<std::out_of_range>([&] { t.split(2, 0); }));
    CHECK(throws<std::out_of_range>([&] { t.duplicate(2); }));
    CHECK(throws<std::out_of_range>([&] { t.remove(2); }));
    CHECK(throws<std::out_of_range>([&] { t.append_to(2, "x"); }));
    CHECK_EQ(t.text(), std::string("first line of the table\nsecond line of the table"));
    t.remove(0);
    t.remove(0);
    CHECK_EQ(t.line_count(), std::size_t(1));
    CHECK(t.line(0).empty());
}

TEST(lines_can_feed_other_lines) {
    LineTable t(filler(18) + "\n" + filler(25, 'k') + "\nzz");
    t.append_to(2, t.line(0));
    t.append_to(2, t.line(2));
    t.append_to(0, t.line(1).substr(5));
    CHECK_EQ(std::string(t.line(2)), "zz" + filler(18) + "zz" + filler(18));
    CHECK_EQ(std::string(t.line(0)), filler(18) + filler(25, 'k').substr(5));
    t.duplicate(2);
    t.join(2);
    CHECK_EQ(t.line_count(), std::size_t(3));
    CHECK_EQ(t.line(2).size(), std::size_t(80));
    CHECK_EQ(t.total_bytes(), t.text().size());
    const std::string first(t.line(0)), last(t.line(2));
    t.swap_lines(0, 2);
    t.swap_lines(1, 1);
    CHECK_EQ(std::string(t.line(0)), last);
    CHECK_EQ(std::string(t.line(2)), first);
    t.indent(1, 20);
    CHECK_EQ(std::string(t.line(1)), std::string(20, ' ') + filler(25, 'k'));
    std::size_t line = 0, col = 0;
    CHECK(t.find(filler(25, 'k').substr(3, 9), line, col));
    CHECK_EQ(line, std::size_t(1));
    CHECK_EQ(col, std::size_t(23));
    CHECK(t.find("", line, col));
    CHECK_EQ(line + col, std::size_t(0));
}

TEST(random_text_edits_agree_with_std_string) {
    std::mt19937 gen(1515);
    for (int round = 0; round < 30; ++round) {
        std::string model = filler(gen() % 30);
        SsoText t(model);
        for (int step = 0; step < 300; ++step) {
            unsigned op = gen() % 10;
            std::size_t pos = model.empty() ? 0 : gen() % (model.size() + 1);
            std::size_t len = gen() % 12;
            if (op == 0) {
                std::string piece = filler(len, 'm');
                t.append(piece);
                model += piece;
            } else if (op == 1) {
                const std::string piece = model.substr(std::min(pos, model.size()), len);
                t.append(t.view().substr(std::min(pos, model.size()), len));
                model += piece;
            } else if (op == 2) {
                const std::string piece = model.substr(model.size() - std::min(len, model.size()));
                t.insert(pos, t.view().substr(t.size() - std::min(len, t.size())));
                model.insert(pos, piece);
            } else if (op < 6) {
                t.erase(pos, len * 2);
                model.erase(pos, len * 2);
            } else if (op == 6) {
                t.shrink_to_fit();
                CHECK(model.size() <= 15 ? t.is_inline() : t.capacity() == model.size());
            } else if (op == 7 && model.size() < 200) {
                t.repeat(len % 3 + 1);
                std::string once = model;
                for (std::size_t k = 0; k < len % 3; ++k) model += once;
            } else if (op == 8) {
                const std::string piece = model.substr(std::min(pos, model.size()), len);
                t.assign(t.view().substr(std::min(pos, model.size()), len));
                model = piece;
            } else {
                SsoText moved(std::move(t));
                t = std::move(moved);
            }
            CHECK_EQ(str(t), model);
            CHECK_EQ(std::strlen(t.c_str()), model.size());
            CHECK(well_formed(t));
        }
    }
}

TEST(random_table_edits_agree_with_a_vector_of_strings) {
    std::mt19937 gen(8128);
    std::vector<std::string> model{filler(20), filler(3), filler(31, 'q')};
    LineTable t(model[0] + "\n" + model[1] + "\n" + model[2]);
    for (int step = 0; step < 1500; ++step) {
        std::size_t i = gen() % model.size(), j = gen() % model.size();
        unsigned op = gen() % 6;
        if (op == 0 && model.size() < 40) {
            std::size_t col = gen() % (model[i].size() + 1);
            t.split(i, col);
            std::string rest = model[i].substr(col);
            model[i].resize(col);
            model.insert(model.begin() + static_cast<std::ptrdiff_t>(i) + 1, rest);
        } else if (op == 1 && i + 1 < model.size()) {
            t.join(i);
            model[i] += model[i + 1];
            model.erase(model.begin() + static_cast<std::ptrdiff_t>(i) + 1);
        } else if (op == 2 && model.size() < 40) {
            t.duplicate(i);
            model.insert(model.begin() + static_cast<std::ptrdiff_t>(i) + 1, std::string(model[i]));
        } else if (op == 3 && model[i].size() < 300) {
            t.append_to(i, t.line(j));
            model[i] += std::string(model[j]);
        } else if (op == 4 && model.size() > 1) {
            t.remove(i);
            model.erase(model.begin() + static_cast<std::ptrdiff_t>(i));
        }
        CHECK_EQ(t.line_count(), model.size());
        std::size_t probe = gen() % model.size();
        CHECK_EQ(std::string(t.line(probe)), model[probe]);
        if (step % 20 == 0) {
            std::string whole;
            for (std::size_t k = 0; k < model.size(); ++k) whole += (k ? "\n" : "") + model[k];
            CHECK_EQ(t.text(), whole);
        }
    }
}

TEST_MAIN

