#include <algorithm>
#include <string>
#include <vector>

#include "mini_test.hpp"
#include "quota.hpp"

const int* max_items_address();
const int* min_items_address();
const int* backoff_address();
const std::string* prefix_address();
int take_in_far_unit();
int alive_batches_in_far_unit();
int crates_alive_in_far_unit();
int crates_alive_while_three_exist();
Batch batch_from_far_unit(int waiting);

struct Parcel : Counted<Parcel> {
    int grams = 0;
};

struct Crate : Counted<Crate> {
    int weight = 0;
};

static int serial_of(const std::string& id) { return std::stoi(id.substr(2)); }

// Runs first: nothing has taken a serial yet.
TEST(first_serial_is_1000) {
    CHECK_EQ(Serials::peek(), 1000);
    CHECK(next_batch_id() == "B-1000");
    CHECK_EQ(Serials::peek(), 1001);
}

TEST(limits_are_objects) {
    const int& max = Quota::kMaxItems;
    const int& min = Quota::kMinItems;
    CHECK_EQ(max, 8);
    CHECK_EQ(min, 2);
    CHECK_EQ(std::min(Quota::kMaxItems, 100), 8);
    CHECK_EQ(std::max(Quota::kMinItems, 1), 2);
    std::vector<int> seen;
    seen.push_back(Quota::kMaxItems);
    seen.push_back(Quota::kMinItems);
    CHECK_EQ(seen[0] + seen[1], 10);
    CHECK(&Quota::kMaxItems == max_items_address());
    CHECK(&Quota::kMinItems == min_items_address());
}

TEST(backoff_table_is_complete) {
    const int (&table)[4] = Quota::kBackoff;
    CHECK_EQ(table[0], 10);
    CHECK_EQ(table[1], 20);
    CHECK_EQ(table[2], 40);
    CHECK_EQ(table[3], 80);
    CHECK(&table[0] == backoff_address());
    CHECK_EQ(backoff_ms(2), 40);
    CHECK_EQ(backoff_ms(3), 80);
}

TEST(late_retries_wait_like_the_last_entry) {
    CHECK_EQ(backoff_ms(4), 80);
    CHECK_EQ(backoff_ms(250), 80);
}

TEST(prefix_is_one_object) {
    const std::string& prefix = Quota::kPrefix;
    CHECK(prefix == "B-");
    CHECK(&prefix == prefix_address());
    CHECK(batch_from_far_unit(4).id.compare(0, prefix.size(), prefix) == 0);
}

TEST(serials_are_shared_by_all_units) {
    const int a = Serials::take();
    const int b = take_in_far_unit();
    const int c = serial_of(next_batch_id());
    const int d = serial_of(batch_from_far_unit(2).id);
    CHECK(a >= 1000);
    CHECK_EQ(b, a + 1);
    CHECK_EQ(c, b + 1);
    CHECK_EQ(d, c + 1);
    CHECK_EQ(Serials::peek(), d + 1);
}

TEST(client_class_opts_in) {
    CHECK_EQ(Counted<Parcel>::alive(), 0);
    CHECK_EQ(Counted<Parcel>::created(), 0);
    {
        Parcel a;
        Parcel b(a);
        CHECK_EQ(Counted<Parcel>::alive(), 2);
        b = a;
        CHECK_EQ(Counted<Parcel>::alive(), 2);
        CHECK_EQ(Counted<Parcel>::created(), 2);
    }
    CHECK_EQ(Counted<Parcel>::alive(), 0);
    CHECK_EQ(Counted<Parcel>::created(), 2);
}

TEST(each_class_has_its_own_counters) {
    const int batches = Counted<Batch>::alive();
    const int parcels = Counted<Parcel>::created();
    Crate crate;
    CHECK_EQ(Counted<Crate>::alive(), 1);
    CHECK_EQ(Counted<Batch>::alive(), batches);
    CHECK_EQ(Counted<Parcel>::created(), parcels);
    CHECK_EQ(crates_alive_in_far_unit(), 1);
    CHECK_EQ(crates_alive_while_three_exist(), 4);
    CHECK_EQ(Counted<Crate>::alive(), 1);
}

TEST(batch_counters_are_shared_by_all_units) {
    const int before = Counted<Batch>::alive();
    const int created = Counted<Batch>::created();
    {
        const Batch far = batch_from_far_unit(30);
        const Batch near = make_batch(1);
        CHECK_EQ(far.items, 8);
        CHECK_EQ(near.items, 0);
        CHECK_EQ(Counted<Batch>::alive(), before + 2);
        CHECK_EQ(alive_batches_in_far_unit(), before + 2);
        const std::string expected = std::to_string(before + 2) + " of " +
                                     std::to_string(Counted<Batch>::created()) + " batches alive, next serial " +
                                     std::to_string(Serials::peek());
        CHECK(audit_line() == expected);
    }
    CHECK_EQ(alive_batches_in_far_unit(), before);
    CHECK(Counted<Batch>::created() >= created + 2);
}

TEST_MAIN
