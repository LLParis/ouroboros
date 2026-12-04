#include <cstring>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "interner.hpp"
#include "mini_test.hpp"

using Id = Interner::Id;

static std::string name(int i) { return "symbol_" + std::to_string(i) + "_" + std::string(i % 13, 'q'); }

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

TEST(handles_point_at_the_same_bytes_forever) {
    Interner in;
    const Id first = in.intern("first_name");
    const char* where = in.c_str(first);
    const std::string_view kept = in.view(first);
    for (int i = 0; i < 5000; ++i) in.intern(name(i));
    CHECK(in.c_str(first) == where);
    CHECK(in.view(first).data() == where);
    CHECK(kept == "first_name");
    CHECK_EQ(std::strcmp(where, "first_name"), 0);
}

TEST(lookups_still_hit_after_growth) {
    Interner in;
    for (int i = 0; i < 3000; ++i) CHECK_EQ(in.intern(name(i)), Id(i));
    for (int i = 0; i < 3000; ++i) {
        CHECK_EQ(in.intern(name(i)), Id(i));
        CHECK(in.find(name(i)).has_value());
        CHECK_EQ(*in.find(name(i)), Id(i));
    }
    CHECK_EQ(in.size(), std::size_t(3000));
}

TEST(strings_from_temporaries) {
    Interner in;
    for (int i = 0; i < 50; ++i) {
        std::string tmp = "temporary-" + std::to_string(i) + std::string(40, 'z');
        CHECK_EQ(in.intern(tmp), Id(i));
        tmp.assign(tmp.size(), '#');
    }
    for (int i = 0; i < 50; ++i) {
        const std::string again = "temporary-" + std::to_string(i) + std::string(40, 'z');
        CHECK_EQ(in.intern(again), Id(i));
    }
    CHECK_EQ(in.size(), std::size_t(50));
    CHECK(!in.find(std::string(52, '#')).has_value());
}

TEST(interning_a_piece_of_its_own_storage) {
    Interner in;
    const Id whole = in.intern("prefix_and_suffix");
    std::vector<Id> ids;
    for (int i = 0; i < 300; ++i) {
        const std::string_view src = in.view(static_cast<Id>(in.size() - 1));
        const std::string_view piece = src.substr(0, src.size() > 1 ? src.size() - 1 : 1);
        in.intern(std::string(i % 7 + 1, 'k') + std::to_string(i));
        ids.push_back(in.intern(piece));
    }
    CHECK(in.view(whole) == "prefix_and_suffix");
    CHECK(in.view(ids[0]) == "prefix_and_suffi");
    for (int i = 0; i < 200; ++i) {
        const std::string_view src = in.view(static_cast<Id>(i));
        CHECK_EQ(in.intern(src), Id(i));
        CHECK_EQ(in.intern(src.substr(0, 3)), *in.find(std::string(src.substr(0, 3))));
    }
    const std::size_t before = in.size();
    in.intern(in.view(whole));
    CHECK_EQ(in.size(), before);
}

TEST(strings_of_every_length) {
    Interner in;
    std::vector<std::string> texts;
    for (std::size_t len : {std::size_t(0), std::size_t(1), Interner::kBlockSize - 2, Interner::kBlockSize - 1,
                            Interner::kBlockSize, Interner::kBlockSize + 1, 3 * Interner::kBlockSize, std::size_t(10000)}) {
        texts.push_back(std::string(len, static_cast<char>('a' + len % 26)));
    }
    std::vector<Id> ids;
    for (const auto& t : texts) {
        ids.push_back(in.intern(t));
        in.intern("filler" + std::to_string(t.size()));
    }
    for (std::size_t i = 0; i < texts.size(); ++i) {
        CHECK(in.view(ids[i]) == texts[i]);
        CHECK_EQ(in.c_str(ids[i])[texts[i].size()], '\0');
        CHECK_EQ(in.intern(texts[i]), ids[i]);
    }
}

TEST(bytes_are_compared_one_by_one) {
    Interner in;
    const std::string a("a\0b", 3), b("a\0c", 3), c("a", 1), d("a\0", 2);
    const Id ia = in.intern(a), ib = in.intern(b), ic = in.intern(c), id = in.intern(d);
    CHECK(ia != ib && ia != ic && ia != id && ib != ic && ib != id && ic != id);
    CHECK_EQ(in.size(), std::size_t(4));
    CHECK_EQ(in.view(ia).size(), std::size_t(3));
    CHECK(in.view(ib) == b);
    CHECK(in.view(id) == d);
    CHECK_EQ(in.intern(std::string("a\0b", 3)), ia);
    CHECK_EQ(in.bytes(), std::size_t(9));
}

TEST(bytes_counts_each_distinct_string_once) {
    Interner in;
    in.intern("abcd");
    in.intern("abcd");
    in.intern("xy");
    in.intern("xy");
    in.intern("");
    CHECK_EQ(in.bytes(), std::size_t(6));
    in.find("zzzzzz");
    CHECK_EQ(in.bytes(), std::size_t(6));
    for (int i = 0; i < 100; ++i) in.intern(name(i % 10));
    std::size_t want = 6;
    for (int i = 0; i < 10; ++i) want += name(i).size();
    CHECK_EQ(in.bytes(), want);
}

TEST(unknown_ids_are_rejected) {
    Interner in;
    CHECK(throws<std::out_of_range>([&] { in.view(0); }));
    in.intern("only");
    CHECK(throws<std::out_of_range>([&] { in.view(1); }));
    CHECK(throws<std::out_of_range>([&] { in.c_str(7); }));
    CHECK(throws<std::out_of_range>([&] { in.view(Id(-1)); }));
    in.clear();
    CHECK(throws<std::out_of_range>([&] { in.view(0); }));
}

TEST(clear_starts_over) {
    Interner in;
    for (int i = 0; i < 500; ++i) in.intern(name(i));
    in.clear();
    CHECK_EQ(in.size(), std::size_t(0));
    CHECK(!in.find(name(3)).has_value());
    CHECK_EQ(in.intern(name(3)), Id(0));
    CHECK_EQ(in.intern(name(1)), Id(1));
    CHECK(in.view(0) == name(3));
    CHECK_EQ(in.intern(name(3)), Id(0));
    for (int i = 0; i < 500; ++i) in.intern(name(i));
    CHECK_EQ(in.size(), std::size_t(500));
    CHECK(in.view(*in.find(name(499))) == name(499));
}

TEST(copies_are_independent) {
    auto* orig = new Interner;
    for (int i = 0; i < 600; ++i) orig->intern(name(i));
    Interner copy(*orig);
    CHECK_EQ(copy.size(), std::size_t(600));
    CHECK(copy.view(5).data() != orig->view(5).data());
    copy.intern("only-in-copy");
    CHECK(!orig->find("only-in-copy").has_value());
    orig->intern("only-in-orig");
    CHECK(!copy.find("only-in-orig").has_value());
    Interner assigned;
    assigned.intern("old");
    assigned = *orig;
    delete orig;
    for (int i = 0; i < 600; ++i) {
        CHECK(copy.view(static_cast<Id>(i)) == name(i));
        CHECK(assigned.view(static_cast<Id>(i)) == name(i));
    }
    CHECK(assigned.view(600) == "only-in-orig");
    CHECK(!assigned.find("old").has_value());
    Interner& self = assigned;
    assigned = self;
    CHECK_EQ(assigned.size(), std::size_t(601));
    CHECK(assigned.view(3) == name(3));
}

TEST(moving_hands_over_the_handles) {
    auto* src = new Interner;
    for (int i = 0; i < 300; ++i) src->intern(name(i));
    const std::string_view kept = src->view(10);
    const char* where = src->c_str(20);
    Interner dst(std::move(*src));
    CHECK_EQ(dst.size(), std::size_t(300));
    CHECK(dst.view(10).data() == kept.data());
    CHECK(dst.c_str(20) == where);
    CHECK_EQ(src->size(), std::size_t(0));
    CHECK_EQ(src->bytes(), std::size_t(0));
    CHECK(!src->find(name(10)).has_value());
    CHECK_EQ(src->intern("abc"), Id(0));
    dst.intern("xyz");
    dst.intern(std::string(100, 'w'));
    CHECK(src->view(0) == "abc");
    CHECK(dst.view(300) == "xyz");
    delete src;
    CHECK(kept == name(10));
    CHECK_EQ(std::string(where), name(20));
    CHECK(dst.view(301) == std::string(100, 'w'));
}

TEST(move_assignment_and_self_move) {
    Interner a, b;
    for (int i = 0; i < 200; ++i) a.intern(name(i));
    b.intern("discarded");
    const std::string_view kept = a.view(7);
    b = std::move(a);
    CHECK_EQ(b.size(), std::size_t(200));
    CHECK(b.view(7).data() == kept.data());
    CHECK(!b.find("discarded").has_value());
    CHECK_EQ(a.size(), std::size_t(0));
    CHECK_EQ(a.intern("fresh"), Id(0));
    b.intern("later");
    CHECK(a.view(0) == "fresh");
    Interner& self = b;
    b = std::move(self);
    CHECK_EQ(b.size(), std::size_t(201));
    CHECK(b.view(7) == name(7));
    CHECK_EQ(*b.find("later"), Id(200));
}

TEST(random_use_matches_a_model) {
    std::mt19937 gen(1234);
    Interner in;
    std::map<std::string, Id> ids;
    std::vector<std::string> by_id;
    std::vector<std::pair<std::string_view, std::string>> kept;
    std::size_t total = 0;
    for (int step = 0; step < 20000; ++step) {
        const unsigned op = gen() % 50;
        std::string s;
        const int len = static_cast<int>(gen() % 40);
        for (int i = 0; i < len; ++i) s.push_back(static_cast<char>('a' + gen() % 3));
        if (op == 0 && step % 9 == 0) {
            in.clear();
            ids.clear();
            by_id.clear();
            kept.clear();
            total = 0;
        } else if (op < 35) {
            const Id got = in.intern(s);
            auto it = ids.find(s);
            if (it == ids.end()) {
                CHECK_EQ(got, Id(by_id.size()));
                ids.emplace(s, got);
                by_id.push_back(s);
                total += s.size();
            } else {
                CHECK_EQ(got, it->second);
            }
            if (step % 11 == 0) kept.emplace_back(in.view(got), s);
        } else if (op < 45) {
            auto it = ids.find(s);
            auto got = in.find(s);
            CHECK_EQ(got.has_value(), it != ids.end());
            if (got) CHECK_EQ(*got, it->second);
        } else if (!by_id.empty()) {
            const Id id = static_cast<Id>(gen() % by_id.size());
            CHECK(in.view(id) == by_id[id]);
        }
        CHECK_EQ(in.size(), by_id.size());
        CHECK_EQ(in.bytes(), total);
    }
    for (const auto& k : kept) CHECK(k.first == k.second);
}

TEST_MAIN
