#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// Names one element of a HandleHeap. A default-constructed handle names
// nothing.
struct Handle {
    std::uint32_t slot = 0xFFFFFFFFu;
    std::uint32_t gen = 0;
    friend bool operator==(const Handle&, const Handle&) = default;
};

// Remembers, for each handle, where its element currently is.
//
// Contract.
//  - acquire() hands out a handle. That handle is valid until its slot is
//    released, by release() or release_all(), and is never valid again after
//    that, whatever happens to the slot later. Two handles that were ever
//    handed out by the same table are never equal.
//  - valid() is false for every handle that is not currently valid: released
//    ones, default-constructed ones, and ones whose slot number the table
//    has never used. It never reads outside the table.
//  - A released slot is used again before a new slot is made, so slots()
//    grows only when acquire() finds no released slot. live() is the number
//    of handles currently valid.
//  - A moved-from table is empty and can be used again.
class SlotTable {
public:
    SlotTable() = default;
    SlotTable(const SlotTable&) = default;
    SlotTable& operator=(const SlotTable&) = default;
    SlotTable(SlotTable&& other) noexcept { swap(other); }
    SlotTable& operator=(SlotTable&& other) noexcept {
        SlotTable taken(std::move(other));
        swap(taken);
        return *this;
    }

    Handle acquire(std::size_t position);
    bool valid(Handle h) const noexcept;
    // h must be valid.
    std::size_t position(Handle h) const noexcept { return slots_[h.slot].position; }
    // slot must be in use.
    void move_to(std::uint32_t slot, std::size_t position) noexcept { slots_[slot].position = position; }
    Handle handle_of(std::uint32_t slot) const noexcept { return Handle{slot, slots_[slot].gen}; }
    void release(std::uint32_t slot) noexcept;
    void release_all() noexcept;

    std::size_t live() const noexcept { return live_; }
    std::size_t slots() const noexcept { return slots_.size(); }

    void swap(SlotTable& other) noexcept {
        slots_.swap(other.slots_);
        std::swap(free_head_, other.free_head_);
        std::swap(live_, other.live_);
    }

private:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFu;
    struct Slot {
        std::size_t position = 0;
        std::uint32_t gen = 1;
        std::uint32_t next_free = kNone;
        bool used = false;
    };
    std::vector<Slot> slots_;
    std::uint32_t free_head_ = kNone;
    std::size_t live_ = 0;
};

