#pragma once
#include <vector>

class Item {
public:
    virtual ~Item() = default;

    // Price of qty units: 2.00 each.
    virtual double cost(int qty) const;
};

class HeavyItem : public Item {
public:
    // A plain item's price plus 5.00 handling per unit, however the item is reached.
    double cost(int qty) const override;
};

// Total price of qty units of each item, each priced by its own kind.
double basket_cost(const std::vector<const Item*>& items, int qty);
