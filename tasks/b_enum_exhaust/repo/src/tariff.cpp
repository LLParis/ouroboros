#include "parcel.hpp"

int postage_cents(int grams, bool fragile) {
    const int fragile_fee = 150;
    return 250 + (grams + 9) / 10;
}
