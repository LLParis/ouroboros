#include <string>

#include "codec.hpp"

static std::string reverse_text(const std::string& text) { return std::string(text.rbegin(), text.rend()); }

static std::string rot13(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>('a' + (c - 'a' + 13) % 26);
        else if (c >= 'A' && c <= 'Z') c = static_cast<char>('A' + (c - 'A' + 13) % 26);
    }
    return out;
}

static Registrar rev_registrar("rev", reverse_text);
static Registrar rot13_registrar("rot13", rot13);
