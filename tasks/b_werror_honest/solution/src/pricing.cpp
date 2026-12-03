#include "shop.hpp"

double discounted(Tier tier, double price) {
    switch (tier) {
        case Tier::Vip:
            price *= 0.9;
            [[fallthrough]];
        case Tier::Member:
            price *= 0.95;
            break;
        case Tier::Bulk:
            price -= 1.0;
            break;
        case Tier::Clearance:
            price *= 0.5;
            break;
        case Tier::Guest:
            break;
    }
    return price;
}
