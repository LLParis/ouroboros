#include <cstddef>
#include <string>
#include <vector>

#include "census.hpp"
#include "client_pools.hpp"
#include "mini_test.hpp"
#include "pool.hpp"
#include "world.hpp"

using Names = std::vector<std::string>;

template <typename P>
static bool stale(const P& pool, Handle handle) {
    try {
        pool.get(handle);
    } catch (const StaleHandle&) {
        return true;
    }
    return false;
}

TEST(a_reused_slot_does_not_revive_old_handles) {
    Pool<int> pool;
    const Handle first = pool.insert(1);
    pool.remove(first);
    const Handle second = pool.insert(2);
    CHECK_EQ(second.slot, first.slot);
    CHECK(!(second == first));
    CHECK(!pool.alive(first));
    CHECK(stale(pool, first));
    CHECK(!pool.remove(first));
    CHECK_EQ(pool.get(second), 2);
    pool.remove(second);
    const Handle third = pool.insert(3);
    CHECK(!pool.alive(first));
    CHECK(!pool.alive(second));
    CHECK(pool.alive(third));
}

TEST(the_slot_freed_last_is_used_first) {
    Pool<int> pool;
    std::vector<Handle> handles;
    for (int i = 0; i < 5; ++i) handles.push_back(pool.insert(i));
    pool.remove(handles[1]);
    pool.remove(handles[3]);
    pool.remove(handles[0]);
    CHECK_EQ(pool.insert(10).slot, 0u);
    CHECK_EQ(pool.insert(11).slot, 3u);
    CHECK_EQ(pool.insert(12).slot, 1u);
    CHECK_EQ(pool.insert(13).slot, 5u);
    CHECK_EQ(pool.capacity(), std::size_t(6));
}

TEST(capacity_follows_the_peak_number_of_objects) {
    Pool<int> pool;
    std::vector<Handle> live;
    for (int round = 0; round < 200; ++round) {
        while (live.size() < 8) live.push_back(pool.insert(round));
        for (int i = 0; i < 5; ++i) {
            pool.remove(live[static_cast<std::size_t>((round + i * 3) % static_cast<int>(live.size()))]);
            live.erase(live.begin() + (round + i * 3) % static_cast<int>(live.size()));
        }
    }
    CHECK(pool.capacity() <= std::size_t(8));
    CHECK_EQ(pool.size(), live.size());
}

TEST(objects_stay_where_they_are) {
    Pool<std::string> pool;
    const Handle first = pool.emplace("first");
    const Handle second = pool.emplace("second");
    const std::string* at_first = &pool.get(first);
    const std::string* at_second = &pool.get(second);
    std::vector<Handle> more;
    for (int i = 0; i < 3000; ++i) more.push_back(pool.emplace(std::to_string(i)));
    for (std::size_t i = 0; i < more.size(); i += 2) pool.remove(more[i]);
    CHECK(at_first == &pool.get(first));
    CHECK(at_second == &pool.get(second));
    CHECK(*at_first == "first");
    CHECK(pool.get(more[2999]) == "2999");
}

TEST(every_object_is_destroyed_exactly_once) {
    Pinned::built = 0;
    Pinned::destroyed = 0;
    {
        Pool<Pinned> pool;
        const std::vector<Handle> handles = fill(pool, 6);
        CHECK_EQ(Pinned::built, 6);
        pool.remove(handles[2]);
        pool.remove(handles[4]);
        CHECK_EQ(Pinned::destroyed, 2);
        CHECK_EQ(pool.get(handles[5]).value, 5);
    }
    CHECK_EQ(Pinned::destroyed, 6);
    {
        Pool<Pinned> pool;
        fill(pool, 3);
        pool.clear();
        CHECK_EQ(Pinned::destroyed, 9);
        fill(pool, 2);
    }
    CHECK_EQ(Pinned::built, 11);
    CHECK_EQ(Pinned::destroyed, 11);
}

TEST(clear_kills_handles_and_starts_again_at_slot_zero) {
    Pool<int> pool;
    const Handle a = pool.insert(1);
    const Handle b = pool.insert(2);
    const Handle c = pool.insert(3);
    pool.remove(b);
    pool.clear();
    CHECK_EQ(pool.size(), std::size_t(0));
    const Handle x = pool.insert(7);
    const Handle y = pool.insert(8);
    const Handle z = pool.insert(9);
    CHECK_EQ(x.slot, 0u);
    CHECK_EQ(y.slot, 1u);
    CHECK_EQ(z.slot, 2u);
    CHECK(!pool.alive(a));
    CHECK(!pool.alive(b));
    CHECK(!pool.alive(c));
    CHECK(stale(pool, a));
    CHECK_EQ(pool.get(x), 7);
    CHECK_EQ(pool.capacity(), std::size_t(3));
}

TEST(the_null_handle_is_never_alive) {
    Pool<int> pool;
    CHECK(!pool.alive(Handle{}));
    const Handle first = pool.insert(1);
    CHECK(!(first == Handle{}));
    CHECK(!pool.alive(Handle{}));
    CHECK(stale(pool, Handle{}));
    CHECK(!pool.remove(Handle{}));
    CHECK(!pool.alive(Handle{9, 1}));
    Pool<std::string> words;
    CHECK(!(words.emplace("w") == Handle{}));
    World world;
    const Handle ada = world.add("ada");
    const Handle bob = world.add("bob");
    CHECK(!(ada == Handle{}));
    const Handle link = world.connect(ada, bob, 2);
    CHECK(!(link == Handle{}));
    CHECK(world.connect(bob, ada, 5) == link);
    CHECK_EQ(degree(world, ada), 1);
    CHECK_EQ(path_weight(world, {ada, bob}), 2);
}

TEST(for_each_goes_by_slot_and_allows_removal) {
    Pool<int> pool;
    std::vector<Handle> handles;
    for (int i = 0; i < 6; ++i) handles.push_back(pool.insert(i * 10));
    pool.remove(handles[4]);
    pool.remove(handles[1]);
    pool.insert(99);
    std::vector<int> seen;
    pool.for_each([&](Handle handle, int& value) {
        seen.push_back(value);
        if (value % 20 == 0) pool.remove(handle);
    });
    CHECK(seen == (std::vector<int>{0, 99, 20, 30, 50}));
    CHECK_EQ(pool.size(), std::size_t(3));
    const Pool<int>& view = pool;
    int sum = 0;
    view.for_each([&](Handle, const int& value) { sum += value; });
    CHECK_EQ(sum, 179);
}

TEST(copies_are_offered_for_copyable_types) {
    Pool<std::string> pool;
    const std::string original = "kept";
    const Handle copy = pool.insert(original);
    pool.get(copy) += "!";
    CHECK(original == "kept");
    CHECK(pool.get(copy) == "kept!");
}

TEST(a_pair_shares_one_link_whichever_way_round) {
    World world;
    const Handle ada = world.add("ada");
    const Handle bob = world.add("bob");
    const Handle first = world.connect(ada, bob, 5);
    const Handle again = world.connect(bob, ada, 9);
    const Handle same_way = world.connect(ada, bob, 3);
    CHECK(again == first);
    CHECK(same_way == first);
    CHECK_EQ(world.link_count(), std::size_t(1));
    CHECK_EQ(world.weight_between(ada, bob), 5);
    CHECK(world.neighbours(ada) == Names{"bob"});
    CHECK(world.dump() == "ada(0)\nbob(0)\nada-bob:5\n");
}

TEST(connect_refuses_dead_ends_and_self_links) {
    World world;
    const Handle ada = world.add("ada");
    const Handle bob = world.add("bob");
    world.remove(bob);
    CHECK(world.connect(ada, bob) == Handle{});
    CHECK(world.connect(bob, ada) == Handle{});
    CHECK(world.connect(ada, ada) == Handle{});
    CHECK(world.connect(ada, Handle{}) == Handle{});
    CHECK_EQ(world.link_count(), std::size_t(0));
    const Handle bea = world.add("bea");
    CHECK(world.connect(ada, bob) == Handle{});
    CHECK(world.linked(world.connect(ada, bea)));
}

TEST(links_die_with_their_ends) {
    World world;
    const Handle hub = world.add("hub", 9);
    std::vector<Handle> rim;
    std::vector<Handle> spokes;
    for (const char* name : {"d", "b", "a", "c"}) {
        rim.push_back(world.add(name));
        spokes.push_back(world.connect(rim.back(), hub, 2));
    }
    const Handle side = world.connect(rim[0], rim[1], 3);
    CHECK(world.neighbours(hub) == (Names{"a", "b", "c", "d"}));
    world.remove(rim[1]);
    CHECK(!world.linked(spokes[1]));
    CHECK(!world.linked(side));
    CHECK(world.linked(spokes[0]));
    CHECK(world.neighbours(hub) == (Names{"a", "c", "d"}));
    world.remove(hub);
    CHECK_EQ(world.link_count(), std::size_t(0));
    CHECK(world.neighbours(rim[0]).empty());
    CHECK(world.dump() == "d(0)\na(0)\nc(0)\n");
    bool threw = false;
    try {
        world.neighbours(hub);
    } catch (const StaleHandle&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(world_handles_stay_dead_when_slots_are_reused) {
    World world;
    const Handle old = world.add("old");
    const Handle keep = world.add("keep");
    const Handle link = world.connect(old, keep, 4);
    world.remove(old);
    const Handle fresh = world.add("fresh");
    CHECK_EQ(fresh.slot, old.slot);
    CHECK(!world.has(old));
    CHECK(!world.linked(link));
    CHECK(world.connect(old, keep) == Handle{});
    const Handle relink = world.connect(fresh, keep, 6);
    CHECK(!world.linked(link));
    CHECK(world.linked(relink));
    CHECK_EQ(world.weight_between(old, keep), 0);
    CHECK(world.dump() == "fresh(0)\nkeep(0)\nfresh-keep:6\n");
}

TEST_MAIN
