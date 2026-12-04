#include "codec.hpp"

#include <string_view>

static_assert(std::string_view(wire::Codec<bool>::kind) == "bool");
static_assert(std::string_view(wire::Codec<std::string>::kind) == "text");
static_assert(std::string_view(wire::Codec<std::vector<std::vector<bool>>>::kind) == "list");
static_assert(std::string_view(wire::Codec<unsigned char>::kind) == "number");

std::string codec_only_forms() {
    return wire::to_wire(std::string("a\"b")) + wire::to_wire(true) +
           wire::to_wire(std::vector<std::string>{"x", "y"}) + wire::to_wire(std::vector<bool>{true, false});
}

bool codec_only_reads(const std::string& text, std::vector<std::string>& out) { return wire::from_wire(text, out); }
