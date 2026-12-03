#include <string>

#include "quota.hpp"

struct Crate : Counted<Crate> {
    int weight = 0;
};

const int* max_items_address() { return &Quota::kMaxItems; }
const int* min_items_address() { return &Quota::kMinItems; }
const int* backoff_address() { return Quota::kBackoff; }
const std::string* prefix_address() { return &Quota::kPrefix; }
int take_in_far_unit() { return Serials::take(); }
int alive_batches_in_far_unit() { return Counted<Batch>::alive(); }
int crates_alive_in_far_unit() { return Counted<Crate>::alive(); }

int crates_alive_while_three_exist() {
    Crate a;
    Crate b(a);
    Crate c;
    c = a;
    return Counted<Crate>::alive();
}

Batch batch_from_far_unit(int waiting) { return make_batch(waiting); }
