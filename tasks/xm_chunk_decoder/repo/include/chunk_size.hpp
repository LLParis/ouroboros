#pragma once
#include <cstdint>

// The value of one hex digit, '0'-'9', 'a'-'f' or 'A'-'F'; -1 for any other
// byte.
int hex_digit(char c) noexcept;

// Appends one hex digit (0..15) to a number being read: on success `value`
// becomes value * 16 + digit and the result is true. When that new value
// would be greater than `limit`, `value` is left alone and the result is
// false. The answer is right for every value, digit and limit, including
// limits close to the largest std::uint64_t.
bool push_hex_digit(std::uint64_t& value, int digit, std::uint64_t limit) noexcept;

