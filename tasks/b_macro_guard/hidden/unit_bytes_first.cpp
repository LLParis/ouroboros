#include "bytes.hpp"
#include "bytes.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "pager.hpp"
#include "budget.hpp"
#include "bytes.hpp"

namespace client {
// Client code uses these names for things of its own.
inline long clamp(long value) { return value < 0 ? 0 : value; }
struct Limits {
    long lo;
    long hi;
    long clamp(long v) const { return std::clamp(v, lo, hi); }
};
}  // namespace client

long page_after_bytes(long offset) {
    const Pager pager(KIB(4), 16);
    return pager.page_of(offset);
}

long std_clamp_after_bytes(long value) { return std::clamp(value, 0L, 10L) + client::clamp(-3); }

long member_clamp_after_bytes(long value) { return client::Limits{2, 5}.clamp(value); }

long capacity_after_bytes(long bytes) { return Budget(bytes).capacity(); }
