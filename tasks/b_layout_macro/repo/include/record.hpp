#pragma once
#include <cstdint>

#ifndef MAX_TAGS
#define MAX_TAGS 4
#endif

struct Record {
    std::uint64_t id;
    std::uint16_t kind;
#ifndef NDEBUG
    std::uint32_t serial;
#endif
    std::uint32_t tag_count;
    std::uint32_t tags[MAX_TAGS];
    double score;
};
