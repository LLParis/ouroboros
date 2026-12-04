#include "shop.hpp"

namespace shop {

void serialize_fields(ser::FieldWriter& w, const Point& p) {
    w.field("x", p.x);
    w.field("y", p.y);
}

void serialize_fields(ser::FieldWriter& w, const Order& order) {
    w.field("id", order.id);
    w.field("items", order.items);
    w.field("note", order.note);
    w.field("tags", order.tags);
    w.field("drop", order.drop);
}

std::string receipt(const Order& order) { return ser::to_text(order); }

}  // namespace shop
