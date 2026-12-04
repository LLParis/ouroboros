#pragma once
#include <cctype>
#include <compare>
#include <string>

// A type of client code with a key of its own (rule K3): the text without
// surrounding spaces, in upper case.
namespace units {

struct Tag {
    std::string text;
    friend auto operator<=>(const Tag&, const Tag&) = default;
};

inline Tag key_of(const Tag& tag) {
    std::size_t first = 0;
    std::size_t last = tag.text.size();
    while (first < last && tag.text[first] == ' ') ++first;
    while (last > first && tag.text[last - 1] == ' ') --last;
    std::string out = tag.text.substr(first, last - first);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return Tag{out};
}

}  // namespace units
