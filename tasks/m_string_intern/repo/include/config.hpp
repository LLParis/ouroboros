#pragma once
#include <cstddef>
#include <map>
#include <string>
#include <string_view>

#include "intern.hpp"

// Parses "key = value" lines. Keys are case-insensitive and interned lower-case
// in the pool, which must outlive the Config. The key ends at the first '='.
// Spaces around keys and values are ignored. Blank lines, lines starting with #
// and lines with no = are skipped.
// A later line for the same key wins.
class Config {
public:
    Config(std::string_view text, InternPool& pool);

    // The value for key, in any case: a view valid while this Config lives.
    // When key is absent, returns fallback itself.
    std::string_view get(std::string_view key, std::string_view fallback) const;

    std::size_t size() const { return entries_.size(); }

private:
    std::map<std::string_view, std::string> entries_;
};

