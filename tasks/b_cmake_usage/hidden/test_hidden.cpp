#include <span>

#include "engine.hpp"
#include "mini_test.hpp"
#include "vec.hpp"

TEST(consumer_sees_wide_ids) {
    static_assert(sizeof(EntityId) == 8);
    World w;
    CHECK(w.spawn({}, {}) == 0x100000001ull);
}

TEST(consumer_reads_entities) {
    World w;
    w.spawn({5, 6}, {7, 8}, 3);
    w.spawn({1, 1}, {1, 1}, 4);
    const std::span<const Entity> all = w.entities();
    CHECK_EQ(all.size(), std::size_t(2));
    CHECK_EQ(all[1].flags, std::uint32_t(4));
    CHECK_EQ(all[0].vel.y, 8.0);
    CHECK(all[1].id == 0x100000002ull);
}

TEST(consumer_steps_world) {
    World w;
    w.spawn({0, 2}, {4, 0});
    w.step(0.25);
    CHECK_EQ(w.entities()[0].pos.x, 1.0);
    CHECK_EQ(w.entities()[0].pos.y, 2.0);
}

TEST(consumer_measures_speed) {
    World w;
    w.spawn({}, {6, 8});
    CHECK_NEAR(w.total_speed(), 10.0, 1e-9);
}

TEST(consumer_links_vecmath) {
    const Vec2 v = add_scaled(Vec2{1, 1}, Vec2{2, 0}, 2.0);
    CHECK_EQ(v.x, 5.0);
    CHECK_NEAR(length(Vec2{5, 12}), 13.0, 1e-9);
}

TEST_MAIN
