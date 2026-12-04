#include "report.hpp"

#include <optional>
#include <utility>

#include "show.hpp"
#include "table.hpp"

namespace shop {

std::string stock_table(const std::vector<Item>& items) {
    show::Table table({"item", "qty", "price", "in stock"});
    for (const Item& item : items) table.add_row(item.name, item.count, item.price, item.count > 0);
    return table.render();
}

std::string summary(const std::vector<Item>& items) {
    int pieces = 0;
    long price_cents = 0;
    std::optional<int> largest;
    for (const Item& item : items) {
        pieces += item.count;
        price_cents += item.price.cents;
        if (!largest || item.count > *largest) largest = item.count;
    }
    const double mean = items.empty() ? 0.0 : static_cast<double>(price_cents) / (100.0 * items.size());
    const std::pair<std::string, int> first =
        items.empty() ? std::pair<std::string, int>("", 0) : std::make_pair(items[0].name, items[0].count);
    std::string out = show::to_text(static_cast<int>(items.size())) + " kinds, ";
    out += show::to_text(pieces) + " pieces, worth " + show::to_text(worth(items));
    out += ", mean price " + show::to_text(mean);
    out += ", first " + show::to_text(first);
    out += ", largest stock " + show::to_text(largest);
    return out;
}

}  // namespace shop
