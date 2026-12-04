#pragma once
#include <cstddef>
#include <vector>

// Hands out fixed-size slots of raw memory, carved from blocks of per_block()
// slots each. A slab never constructs or destroys anything in a slot.
//
// CONSTRUCTION
// - Slab(object_size, alignment, per_block) throws std::invalid_argument when
//   object_size is 0, when alignment is not a power of two (0 is not), or
//   when per_block is 0.
// - slot_size() is object_size rounded up to a multiple of the larger of
//   alignment and alignof(void*); it is therefore never less than
//   sizeof(void*). A free slot's own bytes are the only bookkeeping space a
//   slab has per slot.
// - If the byte size of one slot, or of one block, does not fit in
//   std::size_t, the constructor throws std::length_error. Argument errors
//   are reported first.
// - Construction allocates nothing; block_count() starts at 0.
//
// SLOTS
// - Every slot address is a multiple of alignment(), for any power of two,
//   however large.
// - The slots of a block sit next to each other, slot_size() bytes apart, and
//   the caller may write all slot_size() bytes of a slot it holds.
// - allocate() returns, in this order of preference: the slot that was
//   deallocated most recently and not handed out again since; otherwise the
//   lowest-addressed slot of the newest block that was never handed out;
//   otherwise the first slot of a new block (block_count() grows by one only
//   in this case).
// - Blocks are given back only by the destructor and by move assignment.
//
// CHECKING
// - owns(p) is true exactly when p is the address of a slot of this slab, in
//   use or not. An address inside a slot, or one past a block, is not owned.
// - deallocate(nullptr) does nothing. deallocate(p) with p not owned throws
//   std::invalid_argument and changes nothing. Deallocating a slot that is
//   not in use is not detected and must not be done.
//
// MOVING
// - A moved-from slab keeps its slot_size(), alignment() and per_block(), has
//   block_count() == 0 and live() == 0, and can be used again; it shares
//   nothing with the slab that took its blocks.
// - Move assignment gives back the target's own blocks first. Move-assigning
//   a slab to itself changes nothing.
class Slab {
public:
    Slab(std::size_t object_size, std::size_t alignment, std::size_t per_block);
    ~Slab();
    Slab(const Slab&) = delete;
    Slab& operator=(const Slab&) = delete;
    Slab(Slab&& o) noexcept;
    Slab& operator=(Slab&& o) noexcept;

    void* allocate();
    void deallocate(void* p);
    bool owns(const void* p) const noexcept;

    std::size_t slot_size() const noexcept { return slot_; }
    std::size_t alignment() const noexcept { return align_; }
    std::size_t per_block() const noexcept { return per_block_; }
    // Slots handed out and not yet deallocated.
    std::size_t live() const noexcept { return live_; }
    std::size_t block_count() const noexcept { return blocks_.size(); }

private:
    void release_blocks() noexcept;

    std::size_t slot_ = 0;
    std::size_t align_ = 0;
    std::size_t per_block_ = 0;
    std::vector<char*> blocks_;
    void* free_ = nullptr;   // most recently deallocated slot
    std::size_t fresh_ = 0;  // slots of the newest block handed out so far
    std::size_t live_ = 0;
};

