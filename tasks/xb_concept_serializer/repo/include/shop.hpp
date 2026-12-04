#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "ser/serialize.hpp"

namespace shop {

struct Point {
    int x = 0;
    int y = 0;
};

void serialize_fields(ser::FieldWriter& w, const Point& p);

struct Item {
    std::string name;
    int count = 0;
    double price = 0;

    friend void serialize_fields(ser::FieldWriter& w, const Item& item) {
        w.field("name", item.name);
        w.field("count", item.count);
        w.field("price", item.price);
    }
};

struct Order {
    int id = 0;
    std::vector<Item> items;
    std::optional<std::string> note;
    std::map<std::string, int> tags;
    Point drop;
};

void serialize_fields(ser::FieldWriter& w, const Order& order);

// The JSON text of the order.
std::string receipt(const Order& order);

}  // namespace shop
