#include "wire.hpp"
#include "store.hpp"
#include "clients.hpp"

Layout layout_a() { return LAYOUT_OF_RECORD; }

void fill_via_a(Store& store) {
    store.add(77, 3, 4.5);
    store.add(88, 4, 5.5);
    for (std::uint32_t t = 0; t < 8; ++t) store.add_tag(88, 200 + t);
}

double score_via_a(const Store& store, std::size_t index) { return store.records()[index].score; }
