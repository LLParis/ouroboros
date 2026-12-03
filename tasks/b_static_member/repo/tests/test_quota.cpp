#include <string>

#include "mini_test.hpp"
#include "quota.hpp"

static int serial_of(const std::string& id) { return std::stoi(id.substr(2)); }

TEST(batch_size_rules) {
    CHECK_EQ(batch_size(0), 0);
    CHECK_EQ(batch_size(1), 0);
    CHECK_EQ(batch_size(5), 5);
    CHECK_EQ(batch_size(20), 8);
}

TEST(backoff_first_steps) {
    CHECK_EQ(backoff_ms(0), 10);
    CHECK_EQ(backoff_ms(1), 20);
}

TEST(constants_have_stated_values) {
    CHECK_EQ(Quota::kMaxItems, 8);
    CHECK_EQ(Quota::kMinItems, 2);
    CHECK(Quota::kPrefix == "B-");
}

TEST(batch_ids_count_up) {
    const std::string first = next_batch_id();
    const std::string second = next_batch_id();
    CHECK(first.substr(0, 2) == "B-");
    CHECK(second.substr(0, 2) == "B-");
    CHECK_EQ(serial_of(second), serial_of(first) + 1);
    CHECK_EQ(Serials::peek(), serial_of(second) + 1);
}

TEST(make_batch_fills_in) {
    const int alive = Counted<Batch>::alive();
    const int created = Counted<Batch>::created();
    {
        const Batch batch = make_batch(5);
        CHECK_EQ(batch.items, 5);
        CHECK(batch.id.substr(0, 2) == "B-");
        CHECK_EQ(Counted<Batch>::alive(), alive + 1);
    }
    CHECK_EQ(Counted<Batch>::alive(), alive);
    CHECK(Counted<Batch>::created() > created);
}

TEST(audit_line_text) {
    const Batch batch = make_batch(3);
    const std::string expected = std::to_string(Counted<Batch>::alive()) + " of " +
                                 std::to_string(Counted<Batch>::created()) + " batches alive, next serial " +
                                 std::to_string(Serials::peek());
    CHECK(audit_line() == expected);
}

TEST_MAIN
