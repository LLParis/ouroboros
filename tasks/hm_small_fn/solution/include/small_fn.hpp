#pragma once
#include <cstddef>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

#include "fn_storage.hpp"

// A copyable wrapper for anything that can be called with Args and gives R.
//
// Rules. Each one holds after every member call, including one that throws.
//
//  F1 Placement. Where the callable lives is decided by the placement rule of
//     FnStorage, from the callable's own type. is_inline() reports it and
//     target_address() is where the callable is.
//
//  F2 Lifetime. Every callable that a SmallFn stores is destroyed exactly
//     once: when the SmallFn is destroyed, reset, or given another value by
//     any of the three assignment operators. Nothing is leaked and nothing
//     is destroyed twice.
//
//  F3 Copies. Copying a SmallFn copies its callable, wherever it lives; the
//     two wrappers share nothing. Copy assignment gives the strong guarantee:
//     if copying the callable throws, the target still holds what it held.
//     f = f leaves f unchanged.
//
//  F4 Moves. After a move the target holds the source's callable and the
//     source is empty. A callable on the heap is handed over without being
//     moved or copied itself (target_address() of the target equals what the
//     source's was). f = std::move(f) leaves f unchanged.
//
//  F5 Empty wrappers. A default-constructed, reset or moved-from SmallFn is
//     empty, and so is one made or assigned from a null function pointer or
//     a null pointer to member. An empty SmallFn converts to false, and
//     calling it throws std::bad_function_call.
template <typename Signature>
class SmallFn;

template <typename R, typename... Args>
class SmallFn<R(Args...)> {
    template <typename F, typename D>
    using if_callable = std::enable_if_t<!std::is_same_v<D, SmallFn> && std::is_invocable_r_v<R, D&, Args...>>;

public:
    SmallFn() noexcept = default;

    template <typename F, typename D = std::decay_t<F>, typename = if_callable<F, D>>
    SmallFn(F&& callable) {
        emplace<D>(std::forward<F>(callable));
    }

    SmallFn(const SmallFn& other) {
        if (other.vt_ == nullptr) return;
        void* where = store_.acquire(other.vt_->size, other.vt_->align, other.vt_->nothrow_move);
        try {
            other.vt_->copy(where, other.store_.get());
        } catch (...) {
            store_.release(other.vt_->size, other.vt_->align);
            throw;
        }
        vt_ = other.vt_;
    }

    SmallFn(SmallFn&& other) noexcept { take(other); }

    SmallFn& operator=(const SmallFn& other) {
        SmallFn copy(other);
        swap(copy);
        return *this;
    }

    SmallFn& operator=(SmallFn&& other) noexcept {
        if (this != &other) {
            reset();
            take(other);
        }
        return *this;
    }

    template <typename F, typename D = std::decay_t<F>, typename = if_callable<F, D>>
    SmallFn& operator=(F&& callable) {
        SmallFn fresh(std::forward<F>(callable));
        swap(fresh);
        return *this;
    }

    ~SmallFn() { reset(); }

    void reset() noexcept {
        if (vt_ == nullptr) return;
        vt_->destroy(store_.get());
        store_.release(vt_->size, vt_->align);
        vt_ = nullptr;
    }

    void swap(SmallFn& other) noexcept {
        SmallFn keep;
        keep.take(*this);
        take(other);
        other.take(keep);
    }

    explicit operator bool() const noexcept { return vt_ != nullptr; }
    bool is_inline() const noexcept { return vt_ != nullptr && !store_.on_heap(); }
    // Where the stored callable is, or nullptr when empty.
    const void* target_address() const noexcept { return vt_ != nullptr ? store_.get() : nullptr; }

    R operator()(Args... args) const {
        if (vt_ == nullptr) throw std::bad_function_call();
        return vt_->invoke(store_.get(), std::forward<Args>(args)...);
    }

private:
    struct VTable {
        R (*invoke)(void* self, Args&&... args);
        void (*copy)(void* dst, const void* src);
        // Move constructs at dst from src and destroys src.
        void (*relocate)(void* dst, void* src) noexcept;
        void (*destroy)(void* self) noexcept;
        std::size_t size;
        std::size_t align;
        bool nothrow_move;
    };

    template <typename D>
    static const VTable* table_for() {
        static_assert(std::is_copy_constructible_v<D>, "SmallFn needs a copyable callable");
        static const VTable table = {
            [](void* self, Args&&... args) -> R {
                if constexpr (std::is_void_v<R>) {
                    std::invoke(*static_cast<D*>(self), std::forward<Args>(args)...);
                } else {
                    return std::invoke(*static_cast<D*>(self), std::forward<Args>(args)...);
                }
            },
            [](void* dst, const void* src) { ::new (dst) D(*static_cast<const D*>(src)); },
            [](void* dst, void* src) noexcept {
                ::new (dst) D(std::move(*static_cast<D*>(src)));
                static_cast<D*>(src)->~D();
            },
            [](void* self) noexcept { static_cast<D*>(self)->~D(); },
            sizeof(D),
            alignof(D),
            std::is_nothrow_move_constructible_v<D>,
        };
        return &table;
    }

    template <typename D>
    static bool is_null(const D& callable) {
        if constexpr (std::is_pointer_v<D> || std::is_member_pointer_v<D>) {
            return callable == nullptr;
        } else {
            (void)callable;
            return false;
        }
    }

    // Stores a new callable. The wrapper must be empty.
    template <typename D, typename F>
    void emplace(F&& callable) {
        if (is_null<D>(callable)) return;
        void* where = store_.acquire(sizeof(D), alignof(D), std::is_nothrow_move_constructible_v<D>);
        try {
            ::new (where) D(std::forward<F>(callable));
        } catch (...) {
            store_.release(sizeof(D), alignof(D));
            throw;
        }
        vt_ = table_for<D>();
    }

    // Takes the callable of other. The wrapper must be empty.
    void take(SmallFn& other) noexcept {
        if (other.vt_ == nullptr) return;
        if (other.store_.on_heap()) {
            store_.steal(other.store_);
        } else {
            void* where = store_.acquire(other.vt_->size, other.vt_->align, true);
            other.vt_->relocate(where, other.store_.get());
        }
        vt_ = other.vt_;
        other.vt_ = nullptr;
    }

    FnStorage store_;
    const VTable* vt_ = nullptr;
};

