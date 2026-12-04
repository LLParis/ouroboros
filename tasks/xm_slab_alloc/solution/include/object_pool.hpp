#pragma once
#include <cstddef>
#include <new>
#include <stdexcept>
#include <utility>

#include "slab.hpp"

// A pool of T objects living in the slots of a Slab(sizeof(T), alignof(T),
// per_block).
//
// - create(args...) constructs a T in a slot and returns it. If T's
//   constructor throws, the exception is passed on and the pool is exactly as
//   it was before the call: slab().live() is unchanged and the next create
//   gets the slot the failed one would have used.
// - destroy(obj) runs obj's destructor and gives its slot back. The object
//   is intact while its destructor runs. destroy(nullptr) does nothing.
//   destroy of a pointer the slab does not own throws std::invalid_argument
//   without running any destructor.
// - make(args...) is create wrapped in an Owned handle.
// - The pool must outlive its objects and handles.
//
// Owned is a move-only handle that owns at most one object of its pool.
// - Whatever an Owned holds when it is destroyed, reset, or move-assigned
//   over is destroyed through the pool, exactly once.
// - A moved-from Owned holds nothing. Move-assigning an Owned to itself
//   changes nothing.
// - release() hands the object to the caller without destroying it; the
//   handle then holds nothing.
template <class T>
class ObjectPool {
public:
    class Owned {
    public:
        Owned() noexcept = default;
        Owned(ObjectPool* pool, T* ptr) noexcept : pool_(pool), ptr_(ptr) {}
        Owned(const Owned&) = delete;
        Owned& operator=(const Owned&) = delete;
        Owned(Owned&& o) noexcept : pool_(o.pool_), ptr_(o.ptr_) { o.ptr_ = nullptr; }
        Owned& operator=(Owned&& o) noexcept {
            if (this != &o) {
                reset();
                pool_ = o.pool_;
                ptr_ = o.ptr_;
                o.ptr_ = nullptr;
            }
            return *this;
        }
        ~Owned() { reset(); }

        T* get() const noexcept { return ptr_; }
        T& operator*() const noexcept { return *ptr_; }
        T* operator->() const noexcept { return ptr_; }
        explicit operator bool() const noexcept { return ptr_ != nullptr; }

        T* release() noexcept {
            T* p = ptr_;
            ptr_ = nullptr;
            return p;
        }
        void reset() noexcept {
            if (ptr_) pool_->destroy(ptr_);
            ptr_ = nullptr;
        }

    private:
        ObjectPool* pool_ = nullptr;
        T* ptr_ = nullptr;
    };

    explicit ObjectPool(std::size_t per_block = 64) : slab_(sizeof(T), alignof(T), per_block) {}

    template <class... A>
    T* create(A&&... args) {
        void* slot = slab_.allocate();
        try {
            return ::new (slot) T(std::forward<A>(args)...);
        } catch (...) {
            slab_.deallocate(slot);
            throw;
        }
    }

    void destroy(T* obj) {
        if (!obj) return;
        if (!slab_.owns(obj)) throw std::invalid_argument("ObjectPool::destroy: not an object of this pool");
        obj->~T();
        slab_.deallocate(obj);
    }

    template <class... A>
    Owned make(A&&... args) {
        return Owned(this, create(std::forward<A>(args)...));
    }

    Slab& slab() noexcept { return slab_; }
    const Slab& slab() const noexcept { return slab_; }

private:
    Slab slab_;
};

