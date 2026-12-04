#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Maps integers to strings, range by range. A range [lo, hi) holds every x
// with lo <= x < hi; a range with lo >= hi is empty.
//
// WHAT THE MAP MEANS
// - assign(lo, hi, value) makes every x in [lo, hi) map to value and leaves
//   every other x as it was. erase(lo, hi) makes every x in [lo, hi) unmapped
//   and leaves every other x as it was. An empty range changes nothing.
// - lo and hi may be any std::int64_t, the smallest and the largest included.
//
// HOW IT IS STORED (segments() and segment_count() are part of the contract)
// - The map is a list of segments [lo, hi) -> value, sorted by lo, that do
//   not overlap and are never empty.
// - The list is always the shortest one that describes the mapping: two
//   segments that touch (one ends where the other starts) never hold equal
//   values. This holds after every call, whatever was assigned or erased.
//
// ALIASING
// - The value passed to assign may be a reference to a value stored in this
//   map (for example *find(x)); the call behaves as if the caller had passed
//   a copy made before the call.
//
// POINTERS returned by find stay valid until the next assign, erase or clear.
class IntervalMap {
public:
    struct Segment {
        std::int64_t lo;
        std::int64_t hi;
        std::string value;
        friend bool operator==(const Segment&, const Segment&) = default;
    };

    void assign(std::int64_t lo, std::int64_t hi, const std::string& value);
    void erase(std::int64_t lo, std::int64_t hi);
    void clear() { segs_.clear(); }

    // The value x maps to, or nullptr when x is unmapped.
    const std::string* find(std::int64_t x) const;
    // The segment that contains x: sets lo and hi and returns true, or
    // returns false when x is unmapped.
    bool bounds_at(std::int64_t x, std::int64_t& lo, std::int64_t& hi) const;
    // True exactly when every x in [lo, hi) is mapped. An empty range is
    // covered.
    bool covered(std::int64_t lo, std::int64_t hi) const;

    std::vector<Segment> segments() const;
    std::size_t segment_count() const { return segs_.size(); }
    bool empty() const { return segs_.empty(); }

private:
    struct Tail {
        std::int64_t hi;
        std::string value;
    };

    // Unmaps [lo, hi), which is not empty.
    void carve(std::int64_t lo, std::int64_t hi);

    std::map<std::int64_t, Tail> segs_;  // keyed by lo
};

