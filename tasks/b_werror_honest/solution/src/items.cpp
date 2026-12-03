#include "items.hpp"

double Item::cost(int qty) const { return 2.0 * qty; }

double HeavyItem::cost(int qty) const { return Item::cost(qty) + 5.0 * qty; }

double basket_cost(const std::vector<const Item*>& items, int qty) {
    double total = 0.0;
    for (const Item* item : items) {
        total += item->cost(qty);
    }
    return total;
}
