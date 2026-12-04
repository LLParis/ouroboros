#include "tally.hpp"

#include <charconv>
#include <system_error>

#include "config.hpp"

namespace tally {

bool Counter::add_line(std::string_view line) {
    const std::size_t sep = line.find(cfg::separator);
    if (sep == std::string_view::npos || sep == 0) return false;
    const std::string_view name = line.substr(0, sep);
    const std::string_view digits = line.substr(sep + 1);
    if (digits.empty()) return false;
    long value = 0;
    const char* end = digits.data() + digits.size();
    const auto [ptr, ec] = std::from_chars(digits.data(), end, value);
    if (ec != std::errc() || ptr != end) return false;
    const auto it = totals_.find(name);
    if (it != totals_.end()) {
        it->second += value;
        return true;
    }
    if (totals_.size() >= capacity()) return false;
    totals_.emplace(std::string(name), value);
    return true;
}

std::size_t Counter::capacity() const { return static_cast<std::size_t>(cfg::max_items); }

long Counter::total(std::string_view name) const {
    const auto it = totals_.find(name);
    return it == totals_.end() ? 0 : it->second;
}

std::vector<std::pair<std::string, long>> Counter::rows() const {
    return {totals_.begin(), totals_.end()};
}

}  // namespace tally
