// Built-in filters that recode characters.
#include <string>

#include "register.hpp"

namespace builtin {
namespace {

// Rotates every letter 13 places within its own case; other characters stay.
class Rot13 : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out = text;
        for (char& c : out) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>('a' + (c - 'a' + 13) % 26);
            if (c >= 'A' && c <= 'Z') c = static_cast<char>('A' + (c - 'A' + 13) % 26);
        }
        return out;
    }
};

// Keeps one character of every run of equal neighbours.
class Dedupe : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out;
        for (const char c : text) {
            if (out.empty() || out.back() != c) out.push_back(c);
        }
        return out;
    }
};

}  // namespace

REGISTER_FILTER(Rot13, "rot13", 10);
REGISTER_FILTER(Dedupe, "dedupe", 60);

}  // namespace builtin
