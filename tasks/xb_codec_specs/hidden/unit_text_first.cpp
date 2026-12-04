#include "text_codec.hpp"
#include "text_codec.hpp"
#include "codec.hpp"

std::string text_first_forms() {
    return wire::to_wire(std::vector<int>{1, 2}) + wire::to_wire(false) + wire::to_wire(std::string("q"));
}
