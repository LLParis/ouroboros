#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>

#include "counted.hpp"

// Four doubles that vector code loads with aligned instructions.
struct alignas(32) Mat {
    double v[4];
    friend bool operator==(const Mat&, const Mat&) = default;
};

// A Cell holds nothing (Empty), a value of exactly one of four alternatives
// (Int, Text, Blob, Mat), or, after an assignment that failed half way,
// nothing at all (Valueless).
//
// Contract.
//
//  C1 Storage. The value lives inside the Cell object itself; a Cell never
//     allocates memory of its own. The value sits at an address properly
//     aligned for its type wherever the Cell is: a local variable, a member,
//     an array element, an element of a std::vector, or an object made with
//     new.
//
//  C2 Lifetime. While the cell holds a value, exactly one object of the
//     current alternative exists in it. That object is destroyed exactly
//     once: when the cell gets another value of any alternative, is reset(),
//     is assigned to, is moved from, or is destroyed. Empty and Valueless
//     cells hold no object.
//
//  C3 Emplace. emplace_X() replaces the current value with a copy of the
//     argument and returns a reference to the new value. The argument may be
//     the value this cell currently holds or a part of it. If copying the
//     argument throws, the exception propagates and the cell keeps its old
//     value, unchanged.
//
//  C4 Copies. A copy constructed from a cell is independent of it; a copy of
//     a Valueless cell is Valueless. After a = b, a == b. When a and b hold
//     the same alternative, b's value is assigned to a's value in place.
//     Otherwise a's old value is destroyed first and b's value is copied in
//     after; if that copy throws, the exception propagates and a is left
//     Valueless. Assigning a cell to itself changes nothing.
//
//  C5 Moves. Move construction and move assignment never throw. Afterwards
//     the target holds what the source held and the source is Empty. Moving
//     a cell into itself changes nothing.
//
//  C6 Valueless. A Valueless cell reports kind() == Kind::Valueless and
//     every as_X() on it throws. It can be destroyed, reset, assigned to,
//     emplaced into, copied, moved and swapped like any other cell.
//
//  C7 Access. as_X() returns the value when kind() is X and throws
//     std::logic_error otherwise.
//
//  C8 Equality. Two cells are equal when they have the same kind and equal
//     values; two Blob values are equal when their value fields are. Two
//     Empty cells are equal, and so are two Valueless cells.
//
//  C9 Swap. swap() exchanges the contents of two cells of any kinds; swapping
//     a cell with itself changes nothing. It never throws.
class Cell {
public:
    enum class Kind : unsigned char { Empty, Int, Text, Blob, Mat, Valueless };

    Cell() noexcept {}
    explicit Cell(std::int64_t v);
    explicit Cell(const std::string& s);
    explicit Cell(const Counted& c);
    explicit Cell(const Mat& m);
    Cell(const Cell& other);
    Cell(Cell&& other) noexcept;
    Cell& operator=(const Cell& other);
    Cell& operator=(Cell&& other) noexcept;
    ~Cell();

    std::int64_t& emplace_int(std::int64_t v);
    std::string& emplace_text(const std::string& s);
    Counted& emplace_blob(const Counted& c);
    Mat& emplace_mat(const Mat& m);

    // Destroys the value, if any, and leaves the cell Empty.
    void reset() noexcept;

    Kind kind() const noexcept { return kind_; }
    bool valueless() const noexcept { return kind_ == Kind::Valueless; }

    std::int64_t& as_int();
    const std::int64_t& as_int() const;
    std::string& as_text();
    const std::string& as_text() const;
    Counted& as_blob();
    const Counted& as_blob() const;
    Mat& as_mat();
    const Mat& as_mat() const;

    void swap(Cell& other) noexcept;

    friend bool operator==(const Cell& a, const Cell& b);

private:
    static constexpr std::size_t kSize = std::max({sizeof(std::int64_t), sizeof(std::string), sizeof(Counted), sizeof(Mat)});
    static constexpr std::size_t kAlign = std::max({alignof(std::int64_t), alignof(std::string), alignof(Counted), alignof(Mat)});

    template <typename T>
    T* ptr() noexcept {
        return std::launder(reinterpret_cast<T*>(storage_));
    }
    template <typename T>
    const T* ptr() const noexcept {
        return std::launder(reinterpret_cast<const T*>(storage_));
    }

    void destroy() noexcept;
    void copy_from(const Cell& other);
    void move_from(Cell& other) noexcept;
    void require(Kind k) const;

    alignas(kAlign) unsigned char storage_[kSize];
    Kind kind_ = Kind::Empty;
};

