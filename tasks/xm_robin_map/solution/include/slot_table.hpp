#pragma once
#include <cstddef>
#include <cstdint>
#include <new>

// Raw storage for `capacity()` elements of type E plus one mark per slot.
// The table never constructs or destroys an E; its user does.
//
// - SlotTable() and SlotTable(0) own nothing and allocate nothing.
// - SlotTable(n) owns uninitialized storage for n elements and n marks that
//   are all 0.
// - mark(i) is free for the user; RobinMap keeps 0 there for an empty slot.
// - Move-only. After a move construction or move assignment the source owns
//   nothing (capacity() == 0) and the target owns exactly what the source
//   owned; whatever the target owned before is released exactly once.
//   Assigning a table to itself changes nothing. swap exchanges everything.
// - Every allocation is released exactly once.
template <class E>
class SlotTable {
public:
    SlotTable() noexcept = default;

    explicit SlotTable(std::size_t n) {
        if (n == 0) return;
        marks_ = new std::uint32_t[n]();
        try {
            slots_ = static_cast<E*>(::operator new(n * sizeof(E), std::align_val_t{alignof(E)}));
        } catch (...) {
            delete[] marks_;
            throw;
        }
        cap_ = n;
    }

    ~SlotTable() { release(); }

    SlotTable(const SlotTable&) = delete;
    SlotTable& operator=(const SlotTable&) = delete;

    SlotTable(SlotTable&& o) noexcept : slots_(o.slots_), marks_(o.marks_), cap_(o.cap_) {
        o.slots_ = nullptr;
        o.marks_ = nullptr;
        o.cap_ = 0;
    }

    SlotTable& operator=(SlotTable&& o) noexcept {
        if (this != &o) {
            release();
            slots_ = o.slots_;
            marks_ = o.marks_;
            cap_ = o.cap_;
            o.slots_ = nullptr;
            o.marks_ = nullptr;
            o.cap_ = 0;
        }
        return *this;
    }

    void swap(SlotTable& o) noexcept {
        E* s = slots_;
        slots_ = o.slots_;
        o.slots_ = s;
        std::uint32_t* m = marks_;
        marks_ = o.marks_;
        o.marks_ = m;
        std::size_t c = cap_;
        cap_ = o.cap_;
        o.cap_ = c;
    }

    std::size_t capacity() const noexcept { return cap_; }
    E* at(std::size_t i) const noexcept { return slots_ + i; }
    std::uint32_t& mark(std::size_t i) noexcept { return marks_[i]; }
    std::uint32_t mark(std::size_t i) const noexcept { return marks_[i]; }

private:
    void release() noexcept {
        if (slots_) ::operator delete(slots_, std::align_val_t{alignof(E)});
        delete[] marks_;
        slots_ = nullptr;
        marks_ = nullptr;
        cap_ = 0;
    }

    E* slots_ = nullptr;
    std::uint32_t* marks_ = nullptr;
    std::size_t cap_ = 0;
};

