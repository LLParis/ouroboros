#include "wire.hpp"
#include "store.hpp"

#include <cassert>

static std::uint32_t next_serial = 1;

Record& Store::add(std::uint64_t id, std::uint16_t kind, double score) {
    Record r{};
    r.id = id;
    r.kind = kind;
    r.score = score;
#ifndef NDEBUG
    r.serial = next_serial++;
#else
    (void)next_serial;
#endif
    records_.push_back(r);
    return records_.back();
}

bool Store::add_tag(std::uint64_t id, std::uint32_t tag) {
    for (Record& r : records_) {
        if (r.id == id) {
            if (r.tag_count >= MAX_TAGS) return false;
            r.tags[r.tag_count++] = tag;
            return true;
        }
    }
    return false;
}

const Record* Store::find(std::uint64_t id) const {
    for (const Record& r : records_) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

std::string packet_for(const Record& record) {
    const std::uint64_t id = record.id;
    const double score = record.score;
    std::string out = encode_header(16);
    out.append(reinterpret_cast<const char*>(&id), 8);
    out.append(reinterpret_cast<const char*>(&score), 8);
    return out;
}
