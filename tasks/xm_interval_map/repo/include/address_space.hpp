#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include "interval_map.hpp"

// Hands out blocks of the address range [base, limit) and remembers a tag
// for every block.
//
// - AddressSpace(base, limit) throws std::invalid_argument unless
//   0 <= base <= limit. limit may be as large as the largest std::int64_t.
// - allocate(size, align, tag) throws std::invalid_argument when size <= 0
//   or align is not a positive power of two; nothing changes then.
// - Otherwise allocate returns the lowest address a such that a is a
//   multiple of align and [a, a + size) lies inside [base, limit) and
//   touches no live block; the block [a, a + size) is then live. When no
//   such address exists it returns std::nullopt and nothing changes. The
//   answer is right for every base, limit, size and align, however large:
//   a request that cannot fit is refused, never granted by accident.
// - free(addr) releases the live block that STARTS at addr and returns true.
//   For any other address (free memory, the middle of a block, outside the
//   range) it returns false and nothing changes.
// - Blocks are independent: releasing one never affects another, also when
//   two neighbouring blocks carry the same tag.
// - tag_at(a) is the tag of the live block containing a, or nullptr.
//   tags() maps exactly the addresses of live blocks to their tags (see
//   IntervalMap for its segment rules). used() is the total size of the live
//   blocks and live() their number.
class AddressSpace {
public:
    AddressSpace(std::int64_t base, std::int64_t limit);

    std::optional<std::int64_t> allocate(std::int64_t size, std::int64_t align, const std::string& tag);
    bool free(std::int64_t addr);

    const std::string* tag_at(std::int64_t addr) const { return tags_.find(addr); }
    const IntervalMap& tags() const { return tags_; }
    std::int64_t used() const { return used_; }
    std::size_t live() const { return blocks_.size(); }

private:
    std::int64_t base_;
    std::int64_t limit_;
    std::int64_t used_ = 0;
    std::map<std::int64_t, std::int64_t> blocks_;  // start -> size
    IntervalMap tags_;
};

