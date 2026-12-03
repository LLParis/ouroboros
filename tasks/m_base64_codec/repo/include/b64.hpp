#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Base64 as in RFC 4648 section 4: the alphabet A-Z a-z 0-9 + / with '=' padding.
//
// Encoding turns each group of three bytes into four characters. A last group
// of one byte gives two characters and "==", a last group of two bytes gives
// three characters and "=". The bits a short last group does not fill are zero.
//
// Text is valid only when all of these hold:
//  - Its length is a multiple of four. The empty text is valid and decodes to
//    no bytes.
//  - '=' appears only as the very last character, or as the last two.
//  - Every other character is in the alphabet. Nothing is skipped or folded:
//    no white space, no line breaks, no bytes above 0x7F.
//  - It is exactly what the encoder produces for some input, so the unused low
//    bits of the character before the padding are zero: "QQ==" is valid and
//    "QR==" is not.

using Bytes = std::vector<unsigned char>;

// Length of the encoding of n bytes.
std::size_t b64_encoded_length(std::size_t n);

std::string b64_encode(const unsigned char* data, std::size_t n);
inline std::string b64_encode(const Bytes& bytes) { return b64_encode(bytes.data(), bytes.size()); }

// Number of bytes that text decodes to, or nothing when text is not valid.
std::optional<std::size_t> b64_decoded_length(std::string_view text);

// Decodes text into out, which has room for cap bytes, and returns the number
// of bytes written. Returns nothing, and writes nothing at all, when text is
// not valid or decodes to more than cap bytes. Never writes more bytes than the
// count it returns.
std::optional<std::size_t> b64_decode_into(std::string_view text, unsigned char* out, std::size_t cap);

// The decoded bytes, or nothing when text is not valid.
std::optional<Bytes> b64_decode(std::string_view text);

