#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "sso_text.hpp"

// The lines of a text document. A table always has at least one line.
//
// Every member that takes a line index throws std::out_of_range, and changes
// nothing, when the index does not name an existing line.
class LineTable {
public:
    // Splits text at every '\n'. A text with n newline characters has exactly
    // n + 1 lines, so "" is one empty line and "a\n" is the line "a" followed
    // by an empty line.
    explicit LineTable(std::string_view text);

    std::size_t line_count() const { return lines_.size(); }

    // The contents of line i. The view is good until line i is next modified
    // or the number of lines changes.
    std::string_view line(std::size_t i) const;

    // Appends text to line i. text may be a view of any line of this table,
    // line i included.
    void append_to(std::size_t i, std::string_view text);

    // Splits line i in front of byte col: line i keeps its first col bytes
    // and a new line i + 1 gets the rest. col may equal the line's length.
    // Throws std::out_of_range when col is greater. Works for a table of any
    // size.
    void split(std::size_t i, std::size_t col);

    // Appends line i + 1 to line i and removes line i + 1. Throws
    // std::out_of_range unless both lines exist.
    void join(std::size_t i);

    // Inserts a copy of line i directly after it.
    void duplicate(std::size_t i);

    // Removes line i. Removing the only line leaves one empty line.
    void remove(std::size_t i);

    // The lines with one '\n' between neighbours: the inverse of the
    // constructor.
    std::string text() const;

    // text().size(), without building the text.
    std::size_t total_bytes() const;

    // Exchanges two lines. swap_lines(i, i) changes nothing.
    void swap_lines(std::size_t i, std::size_t j);

    // Puts width spaces in front of line i.
    void indent(std::size_t i, std::size_t width);

    // Finds the first place where needle occurs inside a single line, looking
    // at the lines in order. On success stores the line and byte column and
    // returns true. The empty needle is found at line 0, column 0.
    bool find(std::string_view needle, std::size_t& line, std::size_t& col) const;

private:
    SsoText& at(std::size_t i);

    std::vector<SsoText> lines_;
};

