#include "client_filters.hpp"

namespace {
const bool had_upper = flt::registry().find("upper") != nullptr;
const std::size_t at_startup = flt::registry().size();
}

// The name is taken by a built-in filter: this use is refused.
REGISTER_FILTER(client::Shout, "UPPER", 99);

namespace client {
std::size_t seen_at_startup_elsewhere() { return had_upper ? at_startup : 0; }
}  // namespace client
