#pragma once
#include <string>
#include <vector>

#include "inventory.hpp"

namespace shop {

// A table with the columns item, qty, price and in stock, one row per item.
std::string stock_table(const std::vector<Item>& items);

// One line, for example
//   2 kinds, 12 pieces, worth $0.60, mean price 0.65, first ("nut", 12), largest stock 12
// "first" is the name and count of the first item as a pair (of "" and 0 when there are
// no items), "mean price" is in whole currency units, and "largest stock" is an optional
// that is empty when there are no items.
std::string summary(const std::vector<Item>& items);

}  // namespace shop
