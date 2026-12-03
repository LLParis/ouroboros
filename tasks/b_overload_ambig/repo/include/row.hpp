#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// One line of a report, built cell by cell.
//
// add() chooses how to write a cell from the type of its argument alone. Callers pass
// the value as it is, with no cast and no suffix, and every kind of argument below
// must compile and be written in the form named for it:
//
//   bool                                   yes or no
//   char                                   text, one character long
//   every other integer type, signed or    a whole number, exact over the full range
//     unsigned, of any width               of the type (std::uint64_t included)
//   float, double                          a number with two decimals, as in 2.50
//   a string literal, const char*,         text
//     std::string, std::string_view
//
// Text is written between double quotes, as in "north".
class Row {
public:
    Row& add(double value);
    Row& add(std::string_view text);
    // Added so that whole numbers and flags stop coming out as 5.00 and 1.00.
    Row& add(std::int64_t value);
    Row& add(bool flag);

    std::size_t size() const { return cells_.size(); }

    // The cell as it was written. Throws std::out_of_range unless i < size().
    const std::string& cell(std::size_t i) const { return cells_.at(i); }

    // The cells joined with commas.
    std::string str() const;

private:
    std::vector<std::string> cells_;
};

// A row with one cell per argument, each written as add() would write it.
template <typename... Ts>
Row make_row(const Ts&... values) {
    Row row;
    (row.add(values), ...);
    return row;
}
