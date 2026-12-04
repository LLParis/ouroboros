#pragma once
#include <cstddef>
#include <stdexcept>
#include <string>

#include "expr.hpp"

// ---------------------------------------------------------------------------
// The formula language
//
//   X1  An operand is a number (digits, optionally a '.' and more digits), a
//       name (letters, digits and '_', starting with a letter or '_'), or a
//       formula in parentheses. Spaces and tabs may stand between tokens and
//       mean nothing.
//   X2  From weakest to strongest binding: the binary operators + and -,
//       then * and /, then unary minus, then ^ (power). So "-2^2" is the
//       negative of 2^2, and "-a * b" is (-a) * b.
//   X3  + - * / group from the left: "a - b - c" is (a - b) - c. Power groups
//       from the right: "a^b^c" is a^(b^c).
//   X4  The exponent of a power may itself carry unary minus signs, as in
//       "2^-1" and "a^-b^c", which is a^(-(b^c)). Unary minus signs may be
//       stacked: "--x".
//   X5  The whole text is one formula. Whatever cannot be part of it is a
//       ParseError, and position() is the index, counted from 0, of the
//       first character at which the text stops being a formula. When the
//       text ends too early, that index is the length of the text.
// ---------------------------------------------------------------------------
class ParseError : public std::runtime_error {
public:
    ParseError(std::size_t position, const std::string& what)
        : std::runtime_error(what + " at " + std::to_string(position)), position_(position) {}
    std::size_t position() const { return position_; }

private:
    std::size_t position_;
};

Ptr parse(const std::string& text);
