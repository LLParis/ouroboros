#include "history.hpp"

#include <utility>

History::History(std::size_t limit) : ring_(limit, FullPolicy::Overwrite) {}

void History::add(std::string line) {
    if (ring_.size() > 0 && ring_[ring_.size() - 1] == line) return;
    ring_.push_back(std::move(line));
}

std::string History::undo() {
    auto newest = ring_.pop_back();
    return newest ? std::move(*newest) : std::string();
}

void History::restore_oldest(std::string line) { ring_.push_front(std::move(line)); }

std::vector<std::string> History::recent(std::size_t n) const {
    std::vector<std::string> out;
    for (std::size_t i = ring_.size(); i-- > 0 && out.size() < n;) out.push_back(ring_[i]);
    return out;
}

