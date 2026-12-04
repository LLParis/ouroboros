#pragma once
#include <string>
#include <string_view>

#include "width.hpp"

namespace tally {

// One row of the table: the name left-aligned in a column of name_width characters (a
// longer name is kept whole), one space, then the count in decimal.
std::string format_row(std::string_view name, long count);

}  // namespace tally
