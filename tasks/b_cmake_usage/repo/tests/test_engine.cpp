#include "engine.hpp"
#include "mini_test.hpp"

TEST(ids_are_wide) {
    World w;
    const auto id = w.spawn({1, 2}, {0, 0});
    CHECK(id == 0x100000001ull);
    CHECK(w.spawn({0, 0}, {0, 0}) == 0x100000002ull);
}

TEST(entity_fields_line_up) {
    World w;
    const auto id = w.spawn({1, 2}, {3, 4}, 9);
    const Entity& e = w.entities()[0];
    CHECK(e.id == id);
    CHECK_EQ(e.flags, std::uint32_t(9));
    CHECK_EQ(e.pos.y, 2.0);
    CHECK_EQ(e.vel.x, 3.0);
}

TEST(step_moves_entities) {
    World w;
    w.spawn({1, 1}, {2, -2});
    w.step(0.5);
    CHECK_EQ(w.entities()[0].pos.x, 2.0);
    CHECK_EQ(w.entities()[0].pos.y, 0.0);
}

TEST(total_speed_adds_lengths) {
    World w;
    w.spawn({0, 0}, {3, 4});
    w.spawn({0, 0}, {0, 2});
    CHECK_NEAR(w.total_speed(), 7.0, 1e-9);
}

TEST(vec_helpers_are_usable) {
    CHECK_NEAR(length(add_scaled(Vec2{1, 0}, Vec2{0, 1}, 0.0)), 1.0, 1e-9);
}

TEST_MAIN
