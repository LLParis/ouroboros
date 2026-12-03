#include <string>
#include <vector>

#include "items.hpp"
#include "mini_test.hpp"
#include "shop.hpp"

TEST(tiers_at_another_price) {
    CHECK_NEAR(discounted(Tier::Guest, 40.0), 40.0, 1e-9);
    CHECK_NEAR(discounted(Tier::Member, 40.0), 38.0, 1e-9);
    CHECK_NEAR(discounted(Tier::Clearance, 40.0), 20.0, 1e-9);
}

TEST(vip_and_bulk_at_another_price) {
    CHECK_NEAR(discounted(Tier::Vip, 40.0), 34.2, 1e-9);
    CHECK_NEAR(discounted(Tier::Bulk, 40.0), 39.0, 1e-9);
}

TEST(plain_item_still_plain) {
    const Item plain;
    CHECK_NEAR(plain.cost(3), 6.0, 1e-9);
}

TEST(heavy_items_in_a_basket) {
    const Item plain;
    const HeavyItem a;
    const HeavyItem b;
    CHECK_NEAR(basket_cost({&a, &plain, &b}, 3), 48.0, 1e-9);
    const Item* p = &a;
    CHECK_NEAR(p->cost(1), 7.0, 1e-9);
}

TEST(best_index_edges) {
    CHECK_EQ(best_index({4}), 0);
    CHECK_EQ(best_index({0, 0}), 0);
    CHECK_EQ(best_index({-3}), 0);
    CHECK_EQ(best_index({1, 2, 3}), 2);
    CHECK_EQ(best_index(std::vector<int>{}), -1);
}

TEST(report_any_total) {
    CHECK(report_line("x", -3) == "x: -3 units");
    CHECK(report_line("x", 0) == "x: 0 units");
    CHECK(report_line("y", 9223372036854775807L) == "y: 9223372036854775807 units");
}

TEST(report_any_name) {
    const std::string name(400, 'q');
    CHECK(report_line(name, 5000000000L) == name + ": 5000000000 units");
    CHECK(report_line("", 1) == ": 1 units");
}

TEST_MAIN
