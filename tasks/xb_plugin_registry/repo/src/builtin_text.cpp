// Built-in filters that move or drop characters.
#include <algorithm>
#include <string>

#include "register.hpp"

namespace builtin {

// Drops spaces and tabs at both ends.
class Trim : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        const std::size_t first = text.find_first_not_of(" \t");
        if (first == std::string::npos) return "";
        const std::size_t last = text.find_last_not_of(" \t");
        return text.substr(first, last - first + 1);
    }
};

// Reverses the characters.
class Reverse : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out = text;
        std::reverse(out.begin(), out.end());
        return out;
    }
};

// Replaces every run of spaces by one space.
class Squeeze : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out;
        for (const char c : text) {
            if (c == ' ' && !out.empty() && out.back() == ' ') continue;
            out.push_back(c);
        }
        return out;
    }
};

REGISTER_FILTER(Trim, "trim", 90);
REGISTER_FILTER(Squeeze, "squeeze", 70);
REGISTER_FILTER(Reverse, "reverse", 20);

}  // namespace builtin
