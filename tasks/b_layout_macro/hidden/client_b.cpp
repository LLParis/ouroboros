#include "store.hpp"
#include "wire.hpp"
#include "clients.hpp"

Layout layout_b() { return LAYOUT_OF_RECORD; }

std::uint32_t last_tag_via_b(const Store& store, std::size_t index) {
    const Record& r = store.records()[index];
    return r.tags[r.tag_count - 1];
}
