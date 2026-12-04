#include "fn_storage.hpp"

#include <new>

bool FnStorage::fits_inline(std::size_t size, std::size_t align, bool nothrow_move) noexcept {
    return size <= kInlineSize && align <= kInlineAlign && nothrow_move;
}

void* FnStorage::acquire(std::size_t size, std::size_t align, bool nothrow_move) {
    if (fits_inline(size, align, nothrow_move)) {
        heap_ = nullptr;
        return inline_;
    }
    heap_ = ::operator new(size, std::align_val_t(align));
    return heap_;
}

void FnStorage::release(std::size_t size, std::size_t align) noexcept {
    (void)size;
    if (heap_ != nullptr) {
        ::operator delete(heap_, std::align_val_t(align));
        heap_ = nullptr;
    }
}

void FnStorage::steal(FnStorage& other) noexcept {
    heap_ = other.heap_;
    other.heap_ = nullptr;
}

