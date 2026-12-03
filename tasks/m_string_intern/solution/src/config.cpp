#include "config.hpp"

#include <cctype>

static std::string_view trim(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return s;
}

static std::string to_lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

Config::Config(std::string_view text, InternPool& pool) {
    while (!text.empty()) {
        std::size_t stop = text.find('\n');
        std::string_view line = trim(text.substr(0, stop));
        text.remove_prefix(stop == std::string_view::npos ? text.size() : stop + 1);
        std::size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string_view::npos) continue;
        std::string key = to_lower(trim(line.substr(0, eq)));
        entries_[pool.intern(key)] = std::string(trim(line.substr(eq + 1)));
    }
}

std::string_view Config::get(std::string_view key, std::string_view fallback) const {
    auto it = entries_.find(to_lower(key));
    if (it == entries_.end()) return fallback;
    return it->second;
}

