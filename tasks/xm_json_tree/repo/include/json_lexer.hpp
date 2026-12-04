#pragma once
#include <cstddef>
#include <string>
#include <string_view>

#include "json_value.hpp"

// One token. `offset` is the offset of the token's first byte; for End it is
// the size of the input.
struct Token {
    enum class Kind { End, LBrace, RBrace, LBracket, RBracket, Comma, Colon, String, Number, True, False, Null };
    Kind kind = Kind::End;
    std::size_t offset = 0;
    // String tokens only: the decoded contents. The view is valid only until
    // the next call to Lexer::next() on the same lexer.
    std::string_view text;
    // Number tokens only.
    double number = 0.0;
};

// Splits JSON text into tokens. Every error is a ParseError whose offset is
// the offset of the FIRST byte of the token being read when the problem was
// found (for a string, its opening quote; for a number, its sign or first
// digit; for a word, its first letter; for a stray byte, that byte).
//
// WHITESPACE between tokens is space, tab, line feed and carriage return.
// Nothing else is skipped.
//
// PUNCTUATION: { } [ ] , :
//
// WORDS: a maximal run of ASCII letters, digits and '_' that starts with a
// letter is one word. The words true, false and null are tokens; any other
// word is an error ("nulll", "True", "truex" are errors at their first byte).
//
// NUMBERS follow the JSON grammar exactly:
//   -? (0 | [1-9][0-9]*) (. [0-9]+)? ([eE] [+-]? [0-9]+)?
// A number token is the longest text matching that grammar. It is an error
// if a '-' is not followed by a digit, and it is an error if the byte right
// after the token is an ASCII letter, a digit, '_' or '.'. So "01", "1.",
// ".5", "+1", "-", "1e", "1e+", "0x10" and "1.2.3" are all errors. The value
// is the nearest double; a number too large in magnitude for a finite double
// is an error. "-0" is negative zero.
//
// STRINGS are enclosed in double quotes. Inside:
// - a byte below 0x20 is an error, and so is reaching the end of the input;
// - the escapes \" \\ \/ \b \f \n \r \t stand for one character each, and
//   \uXXXX (exactly four hex digits, either case) for a code point, stored
//   as UTF-8. Any other escape is an error;
// - \uD800..\uDBFF must be followed immediately by \uDC00..\uDFFF; the pair
//   is one code point above U+FFFF, stored as four UTF-8 bytes. A high
//   surrogate without that, or a \uDC00..\uDFFF that does not follow a high
//   surrogate, is an error;
// - \u0000 is allowed and yields a zero byte;
// - every other byte, including 0x7F and above, is copied unchanged and not
//   checked.
//
// Any other byte where a token should start is an error at that byte.
class Lexer {
public:
    explicit Lexer(std::string_view input) : in_(input) {}
    Token next();

private:
    Token lex_string(std::size_t start);
    Token lex_number(std::size_t start);

    std::string_view in_;
    std::size_t pos_ = 0;
    std::string scratch_;  // decoded contents of the latest string token
};

