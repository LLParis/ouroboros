#pragma once
#include <cstddef>
#include <string_view>

#include "json_value.hpp"

// Parses one JSON document.
//
// GRAMMAR (tokens as in json_lexer.hpp)
//   document := value End
//   value    := null | true | false | Number | String | array | object
//   array    := '[' ']'  |  '[' value (',' value)* ']'
//   object   := '{' '}'  |  '{' String ':' value (',' String ':' value)* '}'
// There is exactly one value, and nothing but whitespace after it. Trailing
// commas, missing commas and keys that are not strings are errors.
//
// ERRORS are ParseError. A lexer error keeps the lexer's offset. A grammar
// error reports the offset of the first token that does not fit the grammar
// (for input that ends too early that is the End token, whose offset is the
// size of the input). Empty and all-whitespace input is such an error.
//
// DEPTH: a value that is not inside any array or object has depth 0; the
// elements and member values of a container of depth d have depth d + 1. A
// container may exist only at depth < max_depth, so with max_depth == 2,
// "[[1]]" is fine and "[[[1]]]" is an error. The error's offset is the
// opening bracket or brace of the first container that is too deep.
//
// DUPLICATE KEYS: an object keeps one member per distinct key. When a key
// appears again, the new value replaces the old one and the member stays at
// the position where the key first appeared.
//
// Array elements and object members are kept in document order.
Value parse_json(std::string_view text, std::size_t max_depth = 64);

