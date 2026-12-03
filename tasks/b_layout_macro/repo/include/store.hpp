#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "record.hpp"

// An in-memory catalog of records.
class Store {
public:
    // Appends a record with no tags and returns it.
    Record& add(std::uint64_t id, std::uint16_t kind, double score);

    // Adds a tag to the record with this id. A record holds up to 8 tags. Returns false
    // if the record is full or the id is unknown.
    bool add_tag(std::uint64_t id, std::uint32_t tag);

    const Record* find(std::uint64_t id) const;
    const std::vector<Record>& records() const { return records_; }

private:
    std::vector<Record> records_;
};

// Ids of the records carrying this tag, in insertion order.
std::vector<std::uint64_t> ids_with_tag(const Store& store, std::uint32_t tag);

double total_score(const Store& store);

// Header for a 16-byte payload, then the id and the score as raw little-endian bytes.
std::string packet_for(const Record& record);
