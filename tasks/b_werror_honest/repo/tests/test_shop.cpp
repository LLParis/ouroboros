#include <string>
#include <vector>

#include "items.hpp"
#include "mini_test.hpp"
#include "shop.hpp"

TEST(plain_tiers) {
    CHECK_NEAR(discounted(Tier::Guest, 100.0), 100.0, 1e-9);
    CHECK_NEAR(discounted(Tier::Member, 100.0), 95.0, 1e-9);
    CHECK_NEAR(discounted(Tier::Clearance, 100.0), 50.0, 1e-9);
}

TEST(vip_stacks_member_discount) { CHECK_NEAR(discounted(Tier::Vip, 100.0), 85.5, 1e-9); }

TEST(bulk_is_only_one_off) { CHECK_NEAR(discounted(Tier::Bulk, 100.0), 99.0, 1e-9); }

TEST(heavy_item_through_base) {
    const HeavyItem heavy;
    const Item& item = heavy;
    CHECK_NEAR(item.cost(2), 14.0, 1e-9);
    CHECK_NEAR(heavy.cost(2), 14.0, 1e-9);
}

TEST(basket_prices_each_kind) {
    const Item plain;
    const HeavyItem heavy;
    CHECK_NEAR(basket_cost({&plain, &heavy}, 2), 18.0, 1e-9);
}

TEST(best_index_first_largest) {
    CHECK_EQ(best_index({3, 9, 9, 1}), 1);
    CHECK_EQ(best_index({-5, -2, -9}), 1);
}

TEST(best_index_empty_list) { CHECK_EQ(best_index({}), -1); }

TEST(report_large_total) {
    CHECK(report_line("apples", 12) == "apples: 12 units");
    CHECK(report_line("apples", 5000000000L) == "apples: 5000000000 units");
}

TEST(report_long_name) {
    const std::string name(100, 'n');
    CHECK(report_line(name, 7) == name + ": 7 units");
}

TEST_MAIN
