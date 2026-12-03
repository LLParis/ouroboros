#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// A string_view argument is not assumed to end in a NUL byte. No function reads
// outside the bytes it was given.

// Decodes bytes into code points. A well-formed sequence is one row of table 3-7
// in the Unicode standard: 00..7F | C2..DF 80..BF | E0 A0..BF 80..BF |
// E1..EC 80..BF 80..BF | ED 80..9F 80..BF | EE..EF 80..BF 80..BF |
// F0 90..BF 80..BF 80..BF | F1..F3 80..BF 80..BF 80..BF | F4 80..8F 80..BF 80..BF.
//
// Malformed input never stops decoding. Each maximal subpart yields exactly one
// U+FFFD, where a maximal subpart is the longest prefix of some well-formed
// sequence found at the current position, or one byte if no such prefix exists.
// Examples, in hex:
//   E2 82 41      -> FFFD, 'A'           (E2 82 is a prefix)
//   F0 9F 98 end  -> FFFD                (one subpart, cut off by the end)
//   C0 80         -> FFFD, FFFD          (neither byte starts anything)
//   E0 80 80      -> FFFD, FFFD, FFFD    (E0 80 is not a prefix of any row)
//   ED A0 80      -> FFFD, FFFD, FFFD
//   F4 90 80 80   -> FFFD, FFFD, FFFD, FFFD
std::vector<char32_t> decode(std::string_view bytes);

// Exactly decode(bytes).size(), for any input.
std::size_t count_chars(std::string_view bytes);

// Encodes in the shortest form. Anything that is not a Unicode scalar value (the
// surrogates D800..DFFF inclusive, or anything above 10FFFF) encodes as U+FFFD.
std::string encode(const std::vector<char32_t>& points);

// For well-formed bytes: the longest prefix of at most max_bytes bytes that does
// not split a sequence. max_bytes may be larger than the input.
std::string_view truncate(std::string_view bytes, std::size_t max_bytes);

