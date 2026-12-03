#pragma once
#include <cstddef>
#include <string>
#include <string_view>

// Text held in one array with a gap at the cursor, the way text editors do it.
// The characters before the cursor sit at the start of the array, the
// characters after it sit at the end, and the unused room between them is the
// gap. Any byte value is text, a zero byte included.
//
// Rules for every member:
//  - cursor() is a position from 0 to size(), both included.
//  - Moving the cursor never changes text(). A target outside 0 .. size() is
//    clamped to the nearer end, for move_to and for move_by with any delta.
//  - insert() works for text of any length and for any starting capacity,
//    0 included. It grows the array when the gap is too small, and
//    capacity() >= size() always holds.
//  - The erase calls remove what exists and no more, and return how many
//    characters they removed.
//  - No member reads or writes outside the array.
class GapBuffer {
public:
    explicit GapBuffer(std::size_t capacity = 16);
    ~GapBuffer();
    GapBuffer(const GapBuffer&) = delete;
    GapBuffer& operator=(const GapBuffer&) = delete;

    std::size_t size() const { return cap_ - (gap_end_ - gap_start_); }
    std::size_t cursor() const { return gap_start_; }
    std::size_t capacity() const { return cap_; }

    void move_to(std::size_t pos);
    // Moves the cursor left (negative delta) or right (positive delta).
    void move_by(std::ptrdiff_t delta);

    // Inserts text at the cursor. The cursor ends up just after it.
    void insert(std::string_view text);
    // Removes up to n characters just before the cursor, like backspace.
    std::size_t erase_before(std::size_t n);
    // Removes up to n characters just after the cursor, like delete.
    std::size_t erase_after(std::size_t n);

    // The character at text position i. Throws std::out_of_range unless
    // i < size(). The cursor position does not matter.
    char at(std::size_t i) const;
    // The whole text in order.
    std::string text() const;

private:
    // Makes the gap at least need characters wide.
    void reserve_gap(std::size_t need);

    char* buf_;
    std::size_t cap_;
    std::size_t gap_start_ = 0;  // first index of the gap, which is the cursor
    std::size_t gap_end_;        // one past the last index of the gap
};

