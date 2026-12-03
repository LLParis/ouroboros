#include "slot_map.hpp"

#include <utility>

SlotMap::~SlotMap() { delete[] slots_; }

void SlotMap::grow() {
    std::uint32_t wider = cap_ ? cap_ * 2 : 4;
    Slot* fresh = new Slot[wider];
    for (std::uint32_t i = 0; i < count_; ++i) fresh[i] = std::move(slots_[i]);
    delete[] slots_;
    slots_ = fresh;
    cap_ = wider;
}

SlotMap::Slot* SlotMap::find(Handle h) const {
    if (h.index > count_) return nullptr;
    Slot& s = slots_[h.index];
    if (!s.live || s.generation < h.generation) return nullptr;
    return &s;
}

Handle SlotMap::insert(std::string value) {
    std::uint32_t index;
    if (free_head_ != kNone) {
        index = free_head_;
        free_head_ = slots_[index].next_free;
    } else {
        if (count_ == cap_) grow();
        index = count_++;
    }
    Slot& s = slots_[index];
    s.value = std::move(value);
    s.live = true;
    ++size_;
    return Handle{index, s.generation};
}

bool SlotMap::erase(Handle h) {
    Slot* s = find(h);
    if (!s) return false;
    s->value.clear();
    s->live = false;
    ++s->generation;
    s->next_free = free_head_;
    free_head_ = h.index;
    --size_;
    return true;
}

std::string* SlotMap::get(Handle h) {
    Slot* s = find(h);
    return s ? &s->value : nullptr;
}

const std::string* SlotMap::get(Handle h) const {
    const Slot* s = find(h);
    return s ? &s->value : nullptr;
}

std::vector<Handle> SlotMap::handles() const {
    std::vector<Handle> out;
    for (std::uint32_t i = 0; i < size_; ++i) {
        if (slots_[i].live) out.push_back(Handle{i, slots_[i].generation});
    }
    return out;
}

void SlotMap::clear() {
    for (std::uint32_t i = 0; i < count_; ++i) {
        slots_[i].value.clear();
        slots_[i].live = false;
        slots_[i].next_free = i + 1;
    }
    free_head_ = 0;
    size_ = 0;
}

