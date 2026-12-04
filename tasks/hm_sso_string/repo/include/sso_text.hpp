#pragma once
#include <cstddef>
#include <string_view>

// A byte string that keeps short contents inside the object itself.
//
// Rules. Each holds after every member call, including one that throws.
//
//  T1 Storage. A text is either inline or on the heap. An inline text has
//     capacity() == kInline and owns no heap memory. A heap text has
//     capacity() > kInline and owns exactly one block. Default construction,
//     and construction from at most kInline bytes, give an inline text.
//     Construction from more bytes gives a heap text whose capacity equals
//     its size. capacity() never counts the terminator of T2.
//
//  T2 Terminator. c_str()[size()] is always '\0'. The bytes of a text may
//     themselves be zero; size() is the only length that counts.
//
//  T3 Growth. When append, insert or repeat need more room than capacity(),
//     the new capacity is the larger of the size needed and twice the old
//     capacity. reserve(n) with n > capacity() makes the capacity exactly n
//     and does nothing otherwise. assign() keeps the capacity when the new
//     contents fit and otherwise makes it exactly the new size. clear() and
//     erase() never change the capacity.
//
//  T4 Shrinking. shrink_to_fit() on a heap text of size <= kInline makes it
//     inline again and frees its block; on a larger heap text it makes the
//     capacity equal to the size; on an inline text it does nothing.
//
//  T5 Aliasing. A string_view argument may point into the very text it is
//     passed to, at any offset and of any length, for assign, append and
//     insert. The result is what it would be if the argument had been copied
//     to separate memory before the call. a = a leaves a unchanged.
//
//  T6 Moves. A moved-from text is empty and inline. Moving a text into
//     itself leaves it unchanged. No block is freed twice or lost.
//
//  T7 Limits. No text is longer than kMaxSize. A call that would make one
//     longer, or reserve more, throws std::length_error and changes nothing,
//     for every possible argument value: no size computation may wrap
//     around. insert and erase with pos > size() throw std::out_of_range and
//     change nothing.
class SsoText {
public:
    static constexpr std::size_t kInline = 15;
    static constexpr std::size_t kMaxSize = std::size_t(1) << 30;
    static constexpr std::size_t npos = static_cast<std::size_t>(-1);

    SsoText() noexcept;
    SsoText(std::string_view text);
    SsoText(const SsoText& other);
    SsoText(SsoText&& other) noexcept;
    SsoText& operator=(const SsoText& other);
    SsoText& operator=(SsoText&& other) noexcept;
    ~SsoText();

    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return cap_; }
    bool empty() const noexcept { return size_ == 0; }
    bool is_inline() const noexcept { return cap_ == kInline; }
    const char* data() const noexcept { return cap_ == kInline ? small_ : heap_; }
    const char* c_str() const noexcept { return data(); }
    std::string_view view() const noexcept { return std::string_view(data(), size_); }
    // i must be less than size().
    char operator[](std::size_t i) const noexcept { return data()[i]; }

    void reserve(std::size_t n);
    void shrink_to_fit();
    void clear() noexcept;

    SsoText& assign(std::string_view text);
    SsoText& append(std::string_view text);
    // Inserts text so that its first byte becomes byte pos.
    SsoText& insert(std::size_t pos, std::string_view text);
    // Removes up to count bytes starting at pos; fewer when the text ends first.
    SsoText& erase(std::size_t pos, std::size_t count = npos);
    // Makes the contents count copies of the current contents, one after
    // another. repeat(0) empties the text and repeat(1) changes nothing.
    SsoText& repeat(std::size_t count);

    // -1, 0 or 1 as this text sorts before, equal to or after other. Bytes
    // compare as unsigned values, all size() bytes take part, and a text
    // sorts before every longer text that starts with it.
    int compare(std::string_view other) const noexcept;

    friend bool operator==(const SsoText& a, const SsoText& b) noexcept { return a.compare(b.view()) == 0; }

private:
    char* buf() noexcept { return cap_ == kInline ? small_ : heap_; }
    // Moves the contents to a new heap block of new_cap bytes plus terminator.
    void reallocate(std::size_t new_cap);
    void release() noexcept;

    union {
        char small_[kInline + 1];
        char* heap_;
    };
    std::size_t size_ = 0;
    std::size_t cap_ = kInline;
};

