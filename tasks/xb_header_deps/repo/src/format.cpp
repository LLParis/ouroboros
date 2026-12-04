#include "format.hpp"

namespace tally {

std::string format_row(std::string_view name, long count) {
    std::string out(name);
    if (out.size() < static_cast<std::size_t>(name_width)) out.append(name_width - out.size(), ' ');
    out += ' ';
    out += std::to_string(count);
    return out;
}

}  // namespace tally
