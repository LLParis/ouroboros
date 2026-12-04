#include <cctype>

#include "tally/keys.hpp"

namespace tally {

std::string key_of(const std::string& text) {
    std::string out = text;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

}  // namespace tally
