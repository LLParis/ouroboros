#pragma once
#include <string>

#include "json_value.hpp"

// Writes a value as compact JSON: no whitespace anywhere, array elements and
// object members in stored order, separated by ',' and with ':' after keys.
//
// NUMBERS
// - A finite value that is a whole number with magnitude below 2^53 is
//   written as an integer: digits only, with a leading '-' when negative,
//   never an exponent or a decimal point. Negative zero is written "-0".
// - Any other finite value is written exactly as std::to_chars(first, last,
//   value) writes a double (the shortest text that reads back as the same
//   double).
// - A NaN or infinite number throws std::invalid_argument.
//
// STRINGS (values and keys) are written between double quotes with
// - '"' as \" and '\' as \\ ;
// - the bytes 0x08, 0x09, 0x0A, 0x0C, 0x0D as \b \t \n \f \r ;
// - every other byte below 0x20 as \u00XX with two lowercase hex digits;
// - every other byte, including '/', 0x7F and bytes above it, unchanged.
std::string to_json(const Value& v);

