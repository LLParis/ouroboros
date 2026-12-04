#include "inventory.hpp"

#include <cstdio>

#include "show.hpp"

namespace shop {

void append(std::string& out, const Money& money) {
    const long size = money.cents < 0 ? -money.cents : money.cents;
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%s$%ld.%02ld", money.cents < 0 ? "-" : "", size / 100, size % 100);
    out += buffer;
}

void append(std::string& out, const Item& item) {
    out += item.name;
    out += " x";
    show::append(out, item.count);
    out += " @ ";
    append(out, item.price);
}

Money worth(const std::vector<Item>& items) {
    Money total;
    for (const Item& item : items) total.cents += item.count * item.price.cents;
    return total;
}

}  // namespace shop
