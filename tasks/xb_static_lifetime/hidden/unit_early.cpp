// Second on the link line: these objects are made before the application's own.
#include <cstddef>
#include <string>

#include "journal.hpp"
#include "service.hpp"

namespace {
const std::size_t size_at_start = life::journal().size();
life::Service early("early", 50);
const std::size_t size_after_early = life::journal().size();
}  // namespace

namespace early_unit {
std::size_t at_start() { return size_at_start; }
std::size_t after_early() { return size_after_early; }
life::Service& service() { return early; }
}  // namespace early_unit
