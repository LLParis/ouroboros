#pragma once
#include <string>
#include <vector>

namespace shop {

// An amount of money in cents.
struct Money {
    long cents = 0;
};

struct Item {
    std::string name;
    int count = 0;
    Money price;
};

// "$12.50", "$0.05", and "-$0.50" for a negative amount.
void append(std::string& out, const Money& money);

// "<name> x<count> @ <price>", for example "nut x12 @ $0.05".
void append(std::string& out, const Item& item);

// The value of the whole stock: count times price, summed over the items.
Money worth(const std::vector<Item>& items);

}  // namespace shop
