#pragma once
#include <cstddef>
#include <cstdint>

class Store;

struct Layout {
    std::size_t size, align, id, kind, tag_count, tags, score;
    bool operator==(const Layout&) const = default;
};

#define LAYOUT_OF_RECORD                                                              \
    Layout{sizeof(Record), alignof(Record), offsetof(Record, id), offsetof(Record, kind), \
           offsetof(Record, tag_count), offsetof(Record, tags), offsetof(Record, score)}

Layout layout_a();
Layout layout_b();
Layout layout_c();
std::size_t trailer_size_c();
void fill_via_a(Store& store);
double score_via_a(const Store& store, std::size_t index);
std::uint32_t last_tag_via_b(const Store& store, std::size_t index);
