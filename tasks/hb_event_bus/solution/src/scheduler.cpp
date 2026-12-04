#include "scheduler.hpp"

#include <algorithm>
#include <utility>

void Scheduler::schedule(long delay, Event event) {
    const long due = now_ + std::max(delay, 0L);
    items_.push_back(Item{due, next_order_++, std::move(event)});
}

void Scheduler::advance(long dt) {
    const long end = now_ + dt;
    while (true) {
        std::size_t best = items_.size();
        for (std::size_t i = 0; i < items_.size(); ++i) {
            if (items_[i].due > end) continue;
            if (best == items_.size() || items_[i].due < items_[best].due ||
                (items_[i].due == items_[best].due && items_[i].order < items_[best].order)) {
                best = i;
            }
        }
        if (best == items_.size()) break;
        const Item item = items_[best];
        items_.erase(items_.begin() + static_cast<std::ptrdiff_t>(best));
        now_ = item.due;
        bus_.publish(item.event);
    }
    now_ = end;
}
