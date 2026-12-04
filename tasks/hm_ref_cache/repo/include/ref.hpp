#pragma once
#include <cstddef>
#include <utility>

// Intrusive reference counting with weak handles.
//
// Contract.
//
//  K1 Ownership. An object derived from RefBase is created with new and from
//     then on is owned by the Ref handles that point at it. use_count() is
//     the number of those handles. The object is destroyed exactly once, at
//     the moment that number drops from one to zero, and never while a Ref
//     still points at it.
//
//  K2 Assignment. After a = b, a points at what b pointed at before the
//     statement, for every a and b. In particular b may be a itself, and b
//     may be a Ref stored inside the object that a is the last handle to
//     (as in node = node->next). The same holds for a = std::move(b), which
//     also leaves b empty unless b is a. Moving a Ref never changes a count.
//
//  K3 Weak handles. A Weak never keeps its object alive. lock() gives a Ref
//     to the object while the object is alive and an empty Ref afterwards,
//     and expired() says which of the two it would be. This is true for
//     every Weak, however many were made for the same object, whether each
//     was made from a Ref or copied from another Weak, and in whatever order
//     the Weak handles and the object go away. From the moment an object's
//     destructor starts, every Weak to it is expired.
//
//  K4 Bookkeeping memory. Whatever a Weak needs in order to answer after its
//     object is gone is freed when the object is gone and the last Weak to
//     it is gone, and not before. An object that never had a Weak costs no
//     extra allocation.
class RefBase;

struct WeakBlock {
    std::size_t holders;  // Weak handles, plus one while the object is alive
    RefBase* object;      // nullptr once the object is gone
};

class RefBase {
public:
    RefBase() = default;
    RefBase(const RefBase&) = delete;
    RefBase& operator=(const RefBase&) = delete;

    std::size_t use_count() const noexcept { return strong_; }

protected:
    virtual ~RefBase() = default;

private:
    template <typename T>
    friend class Ref;
    template <typename T>
    friend class Weak;

    void retain() noexcept { ++strong_; }
    void release() noexcept;
    // The block that Weak handles to this object share.
    WeakBlock* weak_block();
    static void drop_holder(WeakBlock* block) noexcept;

    std::size_t strong_ = 0;
    WeakBlock* block_ = nullptr;
};

template <typename T>
class Ref {
public:
    Ref() noexcept = default;
    // Becomes one more owner of p, which may be nullptr.
    explicit Ref(T* p) noexcept : p_(p) {
        if (p_) p_->retain();
    }
    Ref(const Ref& other) noexcept : p_(other.p_) {
        if (p_) p_->retain();
    }
    Ref(Ref&& other) noexcept : p_(other.p_) { other.p_ = nullptr; }

    Ref& operator=(const Ref& other) noexcept {
        if (p_) p_->release();
        p_ = other.p_;
        if (p_) p_->retain();
        return *this;
    }

    Ref& operator=(Ref&& other) noexcept {
        if (p_) p_->release();
        p_ = other.p_;
        other.p_ = nullptr;
        return *this;
    }

    ~Ref() {
        if (p_) p_->release();
    }

    void reset() noexcept { Ref().swap(*this); }
    void swap(Ref& other) noexcept { std::swap(p_, other.p_); }

    T* get() const noexcept { return p_; }
    T* operator->() const noexcept { return p_; }
    T& operator*() const noexcept { return *p_; }
    explicit operator bool() const noexcept { return p_ != nullptr; }
    friend bool operator==(const Ref& a, const Ref& b) noexcept { return a.p_ == b.p_; }

private:
    T* p_ = nullptr;
};

template <typename T, typename... Args>
Ref<T> make_ref(Args&&... args) {
    return Ref<T>(new T(std::forward<Args>(args)...));
}

template <typename T>
class Weak {
public:
    Weak() noexcept = default;
    // A Weak made from an empty Ref is expired from the start.
    explicit Weak(const Ref<T>& strong) : block_(strong ? strong.get()->weak_block() : nullptr) {
        if (block_) ++block_->holders;
    }
    Weak(const Weak& other) noexcept : block_(other.block_) {}
    Weak(Weak&& other) noexcept : block_(other.block_) { other.block_ = nullptr; }

    Weak& operator=(Weak other) noexcept {
        std::swap(block_, other.block_);
        return *this;
    }

    ~Weak() {
        if (block_) RefBase::drop_holder(block_);
    }

    bool expired() const noexcept { return block_ == nullptr || block_->object == nullptr; }

    Ref<T> lock() const noexcept {
        if (expired()) return Ref<T>();
        return Ref<T>(static_cast<T*>(block_->object));
    }

private:
    WeakBlock* block_ = nullptr;
};

