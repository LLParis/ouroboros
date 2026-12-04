#pragma once
#include <string>
#include <vector>

// The base layer: the build setting, the version and a few text helpers (libbase.a).
//
// KV_MAX_KEY is the longest key, in characters, that the store accepts. A build chooses
// the value once (the Makefile calls it LIMITS) and it holds for the whole build: the
// inline code of this header and the compiled code of every library and program all use
// that one value. 32 is only what a build gets that names no value.

#ifndef KV_MAX_KEY
#define KV_MAX_KEY 32
#endif

#define KV_VERSION "1.4"

namespace kv {

inline constexpr int kMaxKey = KV_MAX_KEY;

// Whether `key` may be used as a key: 1 to kMaxKey characters, each of them a lower-case
// letter a-z, a digit, '.', '_' or '-'.
inline bool key_ok(const std::string& key) {
    if (key.empty() || key.size() > static_cast<std::size_t>(kMaxKey)) return false;
    for (const char c : key) {
        const bool fine = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!fine) return false;
    }
    return true;
}

// The text without spaces and tabs at either end.
std::string trim(const std::string& text);

// Whether `text` begins with `prefix`. Every text begins with "".
bool starts_with(const std::string& text, const std::string& prefix);

// The parts with `separator` between neighbours.
std::string join(const std::vector<std::string>& parts, const std::string& separator);

// KV_MAX_KEY and KV_VERSION as libbase.a itself was compiled with them.
int built_max_key();
std::string built_version();

}  // namespace kv
