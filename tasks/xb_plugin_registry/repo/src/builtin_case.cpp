// Built-in filters that change letter case.
#include <cctype>
#include <string>

#include "register.hpp"

namespace {

class Upper : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out = text;
        for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return out;
    }
};

class Lower : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out = text;
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }
};

// Upper-cases the first letter of every word and lower-cases the rest.
class Title : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        std::string out = text;
        bool start = true;
        for (char& c : out) {
            const unsigned char u = static_cast<unsigned char>(c);
            if (std::isalpha(u)) {
                c = static_cast<char>(start ? std::toupper(u) : std::tolower(u));
                start = false;
            } else {
                start = true;
            }
        }
        return out;
    }
};

}  // namespace

REGISTER_FILTER(Upper, "upper", 50);
REGISTER_FILTER(Lower, "lower", 40);
REGISTER_FILTER(Title, "title", 30);
