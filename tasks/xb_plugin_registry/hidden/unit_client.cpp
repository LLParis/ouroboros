#include "client_filters.hpp"

namespace {
const std::size_t at_startup = flt::registry().size();
}

REGISTER_FILTER(client::Shout, "shout", 5);
REGISTER_FILTER(client::Shout, "yell", 4);

namespace client {
REGISTER_FILTER(Mirror, "mirror", 3);
namespace {
REGISTER_FILTER(Mirror, "Echo-2", 2);
}

std::size_t seen_at_startup() { return at_startup; }
int conflicts_seen_by_client() { return flt::registration_conflicts(); }
}  // namespace client
