#pragma once
#include <cstddef>

// The memory behind one SmallFn: a fixed buffer inside the object, or one
// heap block.
//
// Placement rule. A callable lives in the inline buffer exactly when all
// three hold: its size is at most kInlineSize, its alignment is at most
// kInlineAlign, and it can be move constructed without throwing. Every other
// callable lives in a heap block of its size that is aligned for it, whatever
// its alignment. The address handed out is always suitably aligned for the
// callable.
struct FnStorage {
    static constexpr std::size_t kInlineSize = 32;
    static constexpr std::size_t kInlineAlign = 8;

    static bool fits_inline(std::size_t size, std::size_t align, bool nothrow_move) noexcept;

    // Returns the address at which a callable with these properties must be
    // constructed. Allocates when the placement rule says heap. The storage
    // must not hold anything when this is called.
    void* acquire(std::size_t size, std::size_t align, bool nothrow_move);

    // Gives up what acquire() obtained for a callable of this size and
    // alignment. The callable must already be destroyed.
    void release(std::size_t size, std::size_t align) noexcept;

    // Takes over the heap block of other, which must be on the heap. This
    // storage must not hold anything. other is left holding nothing.
    void steal(FnStorage& other) noexcept;

    bool on_heap() const noexcept { return heap_ != nullptr; }
    void* get() const noexcept { return heap_ != nullptr ? heap_ : const_cast<unsigned char*>(inline_); }

    alignas(kInlineAlign) unsigned char inline_[kInlineSize];
    void* heap_ = nullptr;
};

