#pragma once
#include <cstdint>

#define MAX_TAGS 8

struct Record {
    std::uint64_t id;
    std::uint16_t kind;
    std::uint32_t serial;
    std::uint32_t tag_count;
    std::uint32_t tags[MAX_TAGS];
    double score;
};
