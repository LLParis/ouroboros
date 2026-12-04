#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "byte_ring.hpp"

// A bounded log of byte records. When a new record needs room, the oldest
// records are dropped to make it.
//
// Storage. Each record occupies a frame in the ring: a header of kHeader
// bytes holding the payload length as a little-endian 32-bit number, then the
// payload, then as many zero bytes as it takes to make the frame's length a
// multiple of 4. bytes_used() is the sum of the frames of the stored records.
//
// Sequence numbers. The first record ever stored has number 1 and every
// record stored after it has the next number. Only records that are actually
// stored get a number. next_seq() is the number the next stored record will
// get, and oldest_seq() is the number of the oldest record still held, which
// equals next_seq() when the log is empty.
//
// A payload of length 0 is a record like any other.
class RecordLog {
public:
    static constexpr std::size_t kHeader = 4;

    // Throws std::invalid_argument unless capacity_bytes is a multiple of 4
    // and at least 8.
    explicit RecordLog(std::size_t capacity_bytes);

    // Stores a record. A record whose frame is larger than the whole
    // capacity is refused: append returns false, nothing changes, and data
    // is not read. That holds for every value of len. Otherwise the oldest
    // records are dropped, as few as possible, until the frame fits; each one
    // adds 1 to dropped(); and append returns true.
    bool append(const void* data, std::size_t len);
    bool append(std::string_view payload) { return append(payload.data(), payload.size()); }

    // Removes the oldest record and stores its payload in out. Returns false
    // and leaves out alone when the log is empty. Does not count as a drop.
    bool pop_front(std::string& out);

    // Stores the payload of record number seq in out. Returns false and
    // leaves out alone when the log does not hold that record.
    bool get(std::uint64_t seq, std::string& out) const;

    // Like pop_front() but leaves the record in the log.
    bool peek_front(std::string& out) const;

    // Removes every record whose number is below seq and returns how many it
    // removed. These removals do not count as drops. A seq beyond next_seq()
    // empties the log.
    std::size_t trim_before(std::uint64_t seq);

    // Removes every record. Sequence numbers continue where they were, and
    // dropped() is unchanged.
    void clear();

    // The payloads of all records held, oldest first.
    std::vector<std::string> snapshot() const;

    std::size_t count() const { return count_; }
    std::uint64_t next_seq() const { return next_seq_; }
    std::uint64_t oldest_seq() const { return next_seq_ - count_; }
    std::uint64_t dropped() const { return dropped_; }
    std::size_t bytes_used() const { return ring_.size(); }
    std::size_t capacity() const { return ring_.capacity(); }

private:
    // Payload length of the frame that starts offset bytes into the ring.
    bool frame_at(std::size_t offset, std::size_t& len) const;
    void drop_oldest();

    ByteRing ring_;
    std::size_t count_ = 0;
    std::uint64_t next_seq_ = 1;
    std::uint64_t dropped_ = 0;
};

