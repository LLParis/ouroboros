#include <random>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "words.hpp"

using Strings = std::vector<std::string>;
static std::string word(int i) { return "a-word-long-enough-to-need-the-heap-" + std::to_string(i); }
template <typename V>
static Strings all(const V& w) { return Strings(w.begin(), w.end()); }

struct Tracked {
    static inline int live = 0;
    int id;
    explicit Tracked(int i) : id(i) { ++live; }
    Tracked(const Tracked& o) : id(o.id) { ++live; }
    Tracked(Tracked&& o) noexcept : id(o.id) { ++live; }
    Tracked& operator=(const Tracked&) = default;
    ~Tracked() { --live; }
};

TEST(push_own_element_leaving_inline_storage) {
    Words w;
    w.push_back(word(0));
    w.push_back(word(1));
    w.push_back(w[0]);
    CHECK(all(w) == (Strings{word(0), word(1), word(0)}));
}

TEST(insert_own_element_without_growth) {
    Words w;
    for (int i = 0; i < 3; ++i) w.push_back(word(i));
    CHECK_EQ(w.capacity(), std::size_t(4));
    w.insert(w.begin(), w[1]);
    CHECK(all(w) == (Strings{word(1), word(0), word(1), word(2)}));
}

TEST(insert_own_element_with_growth) {
    Words w;
    for (int i = 0; i < 4; ++i) w.push_back(word(i));
    w.insert(w.begin() + 1, w[3]);
    CHECK(all(w) == (Strings{word(0), word(3), word(1), word(2), word(3)}));
}

TEST(moved_from_heap_vector_takes_new_elements) {
    Words a;
    for (int i = 0; i < 8; ++i) a.push_back(word(i));
    Words b(std::move(a));
    CHECK_EQ(a.size(), std::size_t(0));
    for (int i = 0; i < 40; ++i) a.push_back(word(i + 100));
    CHECK_EQ(a.size(), std::size_t(40));
    CHECK(a[39] == word(139));
    CHECK_EQ(b.size(), std::size_t(8));
}

TEST(moved_from_inline_vector_is_empty) {
    Words a;
    a.push_back(word(1));
    Words b;
    for (int i = 0; i < 5; ++i) b.push_back(word(i));
    b = std::move(a);
    CHECK_EQ(a.size(), std::size_t(0));
    CHECK(all(b) == Strings{word(1)});
    a.push_back(word(2));
    CHECK_EQ(a.size(), std::size_t(1));
}

TEST(self_assignment_changes_nothing) {
    Words a, s;
    for (int i = 0; i < 5; ++i) a.push_back(word(i));
    s.push_back(word(8));
    Words& ra = a;
    Words& rs = s;
    a = ra;
    a = std::move(ra);
    s = rs;
    s = std::move(rs);
    CHECK_EQ(a.size(), std::size_t(5));
    CHECK(a[4] == word(4));
    CHECK(all(s) == Strings{word(8)});
}

TEST(every_element_destroyed_exactly_once) {
    Tracked::live = 0;
    {
        SmallVec<Tracked, 2> a;
        for (int i = 0; i < 9; ++i) a.push_back(Tracked(i));
        CHECK_EQ(Tracked::live, 9);
        a.erase(a.begin() + 3);
        a.insert(a.begin(), Tracked(50));
        CHECK_EQ(Tracked::live, 9);
        SmallVec<Tracked, 2> b = a;
        CHECK_EQ(Tracked::live, 18);
        SmallVec<Tracked, 2> c;
        c.push_back(Tracked(1));
        c = std::move(b);
        CHECK_EQ(Tracked::live, 18);
        a = c;
        CHECK_EQ(Tracked::live, 18);
    }
    CHECK_EQ(Tracked::live, 0);
}

template <std::size_t N>
static void random_run(unsigned seed) {
    using V = SmallVec<std::string, N>;
    std::mt19937 gen(seed);
    V v, spare;
    Strings model, spare_model;
    for (int step = 0; step < 1500; ++step) {
        std::size_t n = model.size();
        switch (gen() % 8) {
            case 0: case 1: v.push_back(word(step)); model.push_back(word(step)); break;
            case 2: if (n) { std::string s = model[gen() % n]; std::size_t k = 0; while (model[k] != s) ++k; v.push_back(v[k]); model.push_back(s); } break;
            case 3: { std::size_t at = gen() % (n + 1); v.insert(v.begin() + at, word(step)); model.insert(model.begin() + at, word(step)); break; }
            case 4: if (n) { std::size_t at = gen() % (n + 1), k = gen() % n; std::string s = model[k]; v.insert(v.begin() + at, v[k]); model.insert(model.begin() + at, s); } break;
            case 5: if (n) { std::size_t at = gen() % n; v.erase(v.begin() + at); model.erase(model.begin() + at); } break;
            case 6: spare = v; spare_model = model; if (gen() % 4 == 0) { v.clear(); model.clear(); } break;
            default: if (gen() % 3 == 0) { v = std::move(spare); model = spare_model; spare_model.clear(); } break;
        }
        CHECK(all(v) == model);
        CHECK(all(spare) == spare_model);
    }
}

TEST(matches_std_vector_under_random_load) {
    random_run<1>(1);
    random_run<2>(2);
    random_run<3>(3);
    random_run<5>(4);
}

TEST_MAIN
