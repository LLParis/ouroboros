#include <cstddef>
#include <string>
#include <vector>

#include "census.hpp"
#include "mini_test.hpp"
#include "pool.hpp"
#include "world.hpp"

using Names = std::vector<std::string>;

TEST(insert_and_get) {
    Pool<int> pool;
    const Handle a = pool.insert(10);
    const Handle b = pool.emplace(20);
    CHECK(pool.alive(a));
    CHECK(pool.alive(b));
    CHECK_EQ(pool.get(a), 10);
    CHECK_EQ(pool.get(b), 20);
    pool.get(a) = 11;
    CHECK_EQ(pool.get(a), 11);
    CHECK_EQ(pool.size(), std::size_t(2));
    CHECK(!(a == b));
}

TEST(a_removed_object_leaves_a_dead_handle) {
    Pool<int> pool;
    const Handle a = pool.insert(1);
    const Handle b = pool.insert(2);
    CHECK(pool.remove(a));
    CHECK(!pool.alive(a));
    CHECK(!pool.remove(a));
    CHECK(pool.alive(b));
    CHECK_EQ(pool.size(), std::size_t(1));
    bool threw = false;
    try {
        pool.get(a);
    } catch (const StaleHandle&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(a_freed_slot_is_used_again) {
    Pool<int> pool;
    pool.insert(1);
    const Handle middle = pool.insert(2);
    pool.insert(3);
    pool.remove(middle);
    const Handle again = pool.insert(4);
    CHECK_EQ(again.slot, middle.slot);
    CHECK_EQ(pool.capacity(), std::size_t(3));
    CHECK_EQ(pool.get(again), 4);
}

TEST(for_each_visits_the_live_objects) {
    Pool<int> pool;
    pool.insert(5);
    const Handle gone = pool.insert(6);
    pool.insert(7);
    pool.remove(gone);
    std::vector<int> seen;
    pool.for_each([&](Handle handle, int& value) {
        CHECK(pool.alive(handle));
        seen.push_back(value);
    });
    CHECK(seen == (std::vector<int>{5, 7}));
}

TEST(objects_are_built_from_arguments) {
    Pool<std::string> pool;
    const Handle dashes = pool.emplace(std::size_t(3), '-');
    const Handle word = pool.emplace("word");
    CHECK(pool.get(dashes) == "---");
    CHECK(pool.get(word) == "word");
    pool.clear();
    CHECK_EQ(pool.size(), std::size_t(0));
    CHECK(!pool.alive(word));
}

TEST(world_entities) {
    World world;
    const Handle ada = world.add("ada", 3);
    const Handle bob = world.add("bob");
    CHECK(world.has(ada));
    CHECK(world.entity(ada).name == "ada");
    CHECK_EQ(world.entity(ada).level, 3);
    CHECK_EQ(world.entity(bob).level, 0);
    CHECK_EQ(world.entity_count(), std::size_t(2));
    CHECK(world.remove(bob));
    CHECK(!world.has(bob));
    CHECK(!world.remove(bob));
}

TEST(world_links) {
    World world;
    const Handle ada = world.add("ada");
    const Handle bob = world.add("bob");
    const Handle cy = world.add("cy");
    const Handle link = world.connect(ada, cy, 4);
    world.connect(ada, bob, 2);
    CHECK(world.linked(link));
    CHECK_EQ(world.link_count(), std::size_t(2));
    CHECK(world.neighbours(ada) == (Names{"bob", "cy"}));
    CHECK(world.neighbours(cy) == Names{"ada"});
    CHECK_EQ(world.weight_between(cy, ada), 4);
    CHECK_EQ(world.weight_between(bob, cy), 0);
    CHECK(world.disconnect(link));
    CHECK(world.neighbours(ada) == Names{"bob"});
}

TEST(removing_an_entity_removes_its_links) {
    World world;
    const Handle ada = world.add("ada");
    const Handle bob = world.add("bob");
    const Handle cy = world.add("cy");
    world.connect(ada, bob);
    world.connect(bob, cy);
    world.connect(ada, cy);
    world.remove(bob);
    CHECK_EQ(world.link_count(), std::size_t(1));
    CHECK(world.neighbours(ada) == Names{"cy"});
    CHECK(world.neighbours(cy) == Names{"ada"});
}

TEST(census_of_a_world) {
    World world;
    const Handle ada = world.add("ada", 1);
    const Handle bob = world.add("bob", 2);
    const Handle cy = world.add("cy");
    world.connect(bob, ada, 7);
    world.connect(bob, cy, 2);
    CHECK_EQ(degree(world, bob), 2);
    CHECK_EQ(degree(world, cy), 1);
    CHECK(busiest(world, {ada, bob, cy}) == "bob");
    CHECK(busiest(world, {cy, ada}) == "ada");
    CHECK_EQ(path_weight(world, {ada, bob, cy}), 9);
    CHECK_EQ(path_weight(world, {ada, cy}), -1);
    CHECK(world.dump().find("bob-ada:7") != std::string::npos);
}

TEST_MAIN
