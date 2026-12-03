#include "quota.hpp"

#include <algorithm>

const std::string Quota::kPrefix = "B-";

int batch_size(int waiting) {
    if (waiting < Quota::kMinItems) return 0;
    return std::min(waiting, Quota::kMaxItems);
}

int backoff_ms(int retry) {
    const int last = 3;
    return Quota::kBackoff[std::min(retry, last)];
}

std::string next_batch_id() { return Quota::kPrefix + std::to_string(Serials::take()); }

Batch make_batch(int waiting) {
    Batch batch;
    batch.id = next_batch_id();
    batch.items = batch_size(waiting);
    return batch;
}
