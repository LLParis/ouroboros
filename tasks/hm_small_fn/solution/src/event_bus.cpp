#include "event_bus.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

EventBus::Token EventBus::subscribe(std::string topic, Handler handler) {
    if (!handler) throw std::invalid_argument("EventBus::subscribe: empty handler");
    auto entry = std::make_unique<Entry>();
    entry->token = ++last_token_;
    entry->topic = std::move(topic);
    entry->handler = std::move(handler);
    const Token token = entry->token;
    entries_.push_back(std::move(entry));
    return token;
}

bool EventBus::unsubscribe(Token token) {
    auto it = std::find_if(entries_.begin(), entries_.end(),
                           [&](const std::unique_ptr<Entry>& e) { return e->active && e->token == token; });
    if (it == entries_.end()) return false;
    (*it)->active = false;
    if (depth_ == 0) entries_.erase(it);
    return true;
}

void EventBus::sweep() {
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [](const std::unique_ptr<Entry>& e) { return !e->active; }),
                   entries_.end());
}

std::size_t EventBus::publish(const Event& event) {
    struct Depth {
        EventBus& bus;
        explicit Depth(EventBus& b) : bus(b) { ++bus.depth_; }
        ~Depth() {
            if (--bus.depth_ == 0) bus.sweep();
        }
    } guard(*this);
    std::size_t called = 0;
    const std::size_t count = entries_.size();
    for (std::size_t i = 0; i < count; ++i) {
        Entry& entry = *entries_[i];
        if (!entry.active || entry.topic != event.topic) continue;
        entry.handler(event);
        ++called;
    }
    return called;
}

std::size_t EventBus::subscriber_count(const std::string& topic) const {
    std::size_t count = 0;
    for (const std::unique_ptr<Entry>& e : entries_) {
        if (e->active && e->topic == topic) ++count;
    }
    return count;
}

