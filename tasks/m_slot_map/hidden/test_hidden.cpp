#include <algorithm>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "slot_map.hpp"

using Handles = std::vector<Handle>;

static std::string payload(int i) { return "slot payload number " + std::to_string(i) + ", padded past the small string size"; }

TEST(lookups_on_an_empty_map) {
    SlotMap m;
    CHECK(m.get(Handle{0, 1}) == nullptr);
    CHECK(m.get(Handle{}) == nullptr);
    CHECK(!m.erase(Handle{0, 1}));
    CHECK(!m.alive(Handle{7, 1}));
    CHECK_EQ(m.size(), std::size_t(0));
    CHECK_EQ(m.slot_count(), std::size_t(0));
    CHECK(m.handles().empty());
    m.clear();
    Handle h = m.insert("x");
    CHECK(*m.get(h) == "x");
    CHECK_EQ(m.slot_count(), std::size_t(1));
    CHECK_EQ(m.size(), std::size_t(1));
}

TEST(a_default_handle_is_never_valid) {
    SlotMap m;
    Handle a = m.insert(payload(0));
    CHECK(m.get(Handle{}) == nullptr);
    CHECK(!m.erase(Handle{}));
    CHECK(m.erase(a));
    m.insert(payload(1));
    CHECK(m.get(Handle{}) == nullptr);
    CHECK(!m.alive(Handle{0, 0}));
    CHECK(!m.erase(Handle{}));
    CHECK_EQ(m.size(), std::size_t(1));
}

TEST(an_index_past_the_slots_is_not_valid) {
    SlotMap m;
    for (std::uint32_t n = 1; n <= 40; ++n) {
        m.insert(payload(static_cast<int>(n)));
        for (std::uint32_t generation : {1u, 2u}) {
            CHECK(m.get(Handle{n, generation}) == nullptr);
            CHECK(!m.erase(Handle{n, generation}));
            CHECK(!m.alive(Handle{n + 1000, generation}));
            CHECK(!m.erase(Handle{0xFFFFFFFFu, generation}));
        }
        CHECK_EQ(m.size(), std::size_t(n));
        CHECK_EQ(m.slot_count(), std::size_t(n));
    }
}

TEST(clear_ends_every_handle_for_good) {
    SlotMap m;
    Handles old;
    for (int i = 0; i < 5; ++i) old.push_back(m.insert(payload(i)));
    m.clear();
    CHECK_EQ(m.size(), std::size_t(0));
    CHECK_EQ(m.slot_count(), std::size_t(5));
    CHECK(m.handles().empty());
    for (Handle h : old) CHECK(!m.alive(h));
    Handles fresh;
    for (int i = 10; i < 15; ++i) fresh.push_back(m.insert(payload(i)));
    CHECK_EQ(m.slot_count(), std::size_t(5));
    CHECK_EQ(m.size(), std::size_t(5));
    for (Handle h : old) {
        CHECK(m.get(h) == nullptr);
        CHECK(!m.erase(h));
        for (Handle f : fresh) CHECK(!(f == h));
    }
    for (int i = 0; i < 5; ++i) CHECK(*m.get(fresh[i]) == payload(10 + i));
    CHECK_EQ(m.size(), std::size_t(5));
}

TEST(inserts_after_clear_can_outgrow_the_old_slots) {
    SlotMap m;
    for (int i = 0; i < 3; ++i) m.insert(payload(i));
    m.clear();
    Handles fresh;
    for (int i = 0; i < 10; ++i) fresh.push_back(m.insert(payload(100 + i)));
    std::set<std::uint32_t> indexes;
    for (int i = 0; i < 10; ++i) {
        CHECK(m.alive(fresh[i]));
        CHECK(*m.get(fresh[i]) == payload(100 + i));
        indexes.insert(fresh[i].index);
    }
    CHECK_EQ(indexes.size(), std::size_t(10));
    CHECK_EQ(m.size(), std::size_t(10));
    CHECK_EQ(m.slot_count(), std::size_t(10));
    CHECK_EQ(m.handles().size(), std::size_t(10));
}

TEST(handles_skips_erased_slots) {
    SlotMap m;
    Handles h;
    for (int i = 0; i < 6; ++i) h.push_back(m.insert(payload(i)));
    CHECK(m.erase(h[0]));
    CHECK(m.erase(h[2]));
    CHECK(m.handles() == (Handles{h[1], h[3], h[4], h[5]}));
    CHECK(m.erase(h[5]));
    CHECK(m.handles() == (Handles{h[1], h[3], h[4]}));
    Handle again = m.insert(payload(9));
    CHECK_EQ(again.index, h[5].index);
    CHECK(m.handles() == (Handles{h[1], h[3], h[4], again}));
}

TEST(the_most_recently_erased_slot_is_reused_first) {
    SlotMap m;
    Handle a = m.insert(payload(0)), b = m.insert(payload(1)), c = m.insert(payload(2));
    CHECK(m.erase(a));
    CHECK(m.erase(c));
    Handle d = m.insert(payload(3)), e = m.insert(payload(4)), f = m.insert(payload(5));
    CHECK_EQ(d.index, c.index);
    CHECK_EQ(e.index, a.index);
    CHECK_EQ(f.index, std::uint32_t(3));
    CHECK_EQ(m.slot_count(), std::size_t(4));
    CHECK(*m.get(b) == payload(1));
    CHECK(*m.get(e) == payload(4));
}

TEST(one_slot_through_many_generations) {
    SlotMap m;
    Handles old;
    std::set<std::uint32_t> generations;
    for (int i = 0; i < 1000; ++i) {
        Handle h = m.insert(payload(i));
        CHECK_EQ(h.index, std::uint32_t(0));
        CHECK(*m.get(h) == payload(i));
        for (std::size_t k = old.size() > 6 ? old.size() - 6 : 0; k < old.size(); ++k) CHECK(!m.alive(old[k]));
        if (!old.empty()) CHECK(!m.erase(old.front()));
        generations.insert(h.generation);
        old.push_back(h);
        CHECK(m.erase(h));
        CHECK(!m.erase(h));
        CHECK(m.get(h) == nullptr);
    }
    CHECK_EQ(generations.size(), std::size_t(1000));
    CHECK_EQ(m.slot_count(), std::size_t(1));
    CHECK_EQ(m.size(), std::size_t(0));
}

TEST(random_operations_match_a_model) {
    std::mt19937 gen(90210);
    SlotMap m;
    Handles issued;
    std::vector<std::pair<Handle, std::string>> live;
    std::size_t peak = 0;
    auto lookup = [&](Handle h) {
        return std::find_if(live.begin(), live.end(), [&](const auto& entry) { return entry.first == h; });
    };
    for (int step = 0; step < 5000; ++step) {
        unsigned op = gen() % 10;
        if (op < 4 || issued.empty()) {
            std::string v = payload(step);
            Handle h = m.insert(v);
            for (Handle earlier : issued) CHECK(!(earlier == h));
            issued.push_back(h);
            live.push_back({h, v});
            peak = std::max(peak, live.size());
        } else if (op < 8) {
            Handle h = issued[gen() % issued.size()];
            auto it = lookup(h);
            CHECK_EQ(m.erase(h), it != live.end());
            if (it != live.end()) live.erase(it);
        } else if (op == 8 && step % 25 == 0) {
            m.clear();
            live.clear();
        } else {
            Handle bogus{static_cast<std::uint32_t>(gen() % 80), static_cast<std::uint32_t>(gen() % 5)};
            auto it = lookup(bogus);
            CHECK_EQ(m.alive(bogus), it != live.end());
        }
        Handle probe = issued[gen() % issued.size()];
        auto it = lookup(probe);
        const std::string* got = m.get(probe);
        CHECK_EQ(got != nullptr, it != live.end());
        if (got) CHECK(*got == it->second);
        CHECK_EQ(m.size(), live.size());
        CHECK_EQ(m.slot_count(), peak);
        if (step % 16 == 0) {
            Handles want;
            for (const auto& entry : live) want.push_back(entry.first);
            std::sort(want.begin(), want.end(), [](Handle x, Handle y) { return x.index < y.index; });
            CHECK(m.handles() == want);
        }
    }
}

TEST_MAIN
