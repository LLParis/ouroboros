#include "scheduler.hpp"

#include <algorithm>
#include <utility>

void Scheduler::schedule(long delay, Event event) {
    const long due = now_ + std::max(delay, 0L);
    items_.push_back(Item{due, next_order_++, std::move(event)});
}

void Scheduler::advance(long dt) {
    const long end = now_ + dt;
    std::vector<Item> due;
    std::vector<Item> later;
    for (Item& item : items_) (item.due <= end ? due : later).push_back(std::move(item));
    items_ = std::move(later);
    std::sort(due.begin(), due.end(), [](const Item& a, const Item& b) {
        return a.due != b.due ? a.due < b.due : a.order < b.order;
    });
    for (const Item& item : due) {
        now_ = item.due;
        bus_.publish(item.event);
    }
    now_ = end;
}
