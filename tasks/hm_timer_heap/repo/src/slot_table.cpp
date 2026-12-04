#include "slot_table.hpp"

Handle SlotTable::acquire(std::size_t position) {
    std::uint32_t slot;
    if (free_head_ != kNone) {
        slot = free_head_;
        free_head_ = slots_[slot].next_free;
    } else {
        slots_.emplace_back();
        slot = static_cast<std::uint32_t>(slots_.size() - 1);
    }
    Slot& s = slots_[slot];
    s.position = position;
    s.used = true;
    ++live_;
    return Handle{slot, s.gen};
}

bool SlotTable::valid(Handle h) const noexcept {
    return h.slot < slots_.size() && slots_[h.slot].used && slots_[h.slot].gen == h.gen;
}

void SlotTable::release(std::uint32_t slot) noexcept {
    Slot& s = slots_[slot];
    s.used = false;
    s.next_free = free_head_;
    free_head_ = slot;
    --live_;
}

void SlotTable::release_all() noexcept {
    free_head_ = kNone;
    for (std::uint32_t i = static_cast<std::uint32_t>(slots_.size()); i-- > 0;) {
        slots_[i].used = false;
        slots_[i].next_free = free_head_;
        free_head_ = i;
    }
    live_ = 0;
}

