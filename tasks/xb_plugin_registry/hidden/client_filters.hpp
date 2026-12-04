#pragma once
#include <string>

#include "register.hpp"

namespace client {

class Shout : public flt::Filter {
public:
    std::string apply(const std::string& text) const override { return text + "!"; }
};

class Mirror : public flt::Filter {
public:
    std::string apply(const std::string& text) const override {
        return text + std::string(text.rbegin(), text.rend());
    }
};

// What the registry held when client code first looked at it during start-up.
std::size_t seen_at_startup();
std::size_t seen_at_startup_elsewhere();
int conflicts_seen_by_client();

}  // namespace client
