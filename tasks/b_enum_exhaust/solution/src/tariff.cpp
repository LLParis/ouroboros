#include "parcel.hpp"

int postage_cents(int grams, bool fragile) {
    const int fragile_fee = 150;
    const int postage = 250 + (grams + 9) / 10;
    return fragile ? postage + fragile_fee : postage;
}
