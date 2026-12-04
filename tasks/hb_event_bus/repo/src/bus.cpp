#include "bus.hpp"

#include <algorithm>
#include <deque>
#include <utility>
#include <vector>

namespace detail {

struct Entry {
    const std::uint64_t id;
    std::string pattern;
    int priority;
    Handler handler;
};

struct BusState {
    std::vector<Entry> entries;
    std::uint64_t next_id = 1;
};

}  // namespace detail

namespace {

using detail::BusState;
using detail::Entry;

bool matches(const std::string& pattern, const std::string& topic) {
    if (pattern == "*") return true;
    if (pattern.size() > 2 && pattern.compare(pattern.size() - 2, 2, ".*") == 0) {
        const std::string prefix = pattern.substr(0, pattern.size() - 2);
        return topic.size() > prefix.size() && topic.compare(0, prefix.size(), prefix) == 0;
    }
    return pattern == topic;
}

const Entry* find(const BusState& state, std::uint64_t id) {
    for (const Entry& entry : state.entries) {
        if (entry.id == id) return &entry;
    }
    return nullptr;
}

std::size_t deliver(BusState& state, const Event& event) {
    std::vector<Handler> handlers;
    for (const Entry& entry : state.entries) {
        if (matches(entry.pattern, event.topic)) handlers.push_back(entry.handler);
    }
    for (const Handler& handler : handlers) handler(event);
    return handlers.size();
}

}  // namespace

Subscription::~Subscription() {
}

Subscription& Subscription::operator=(Subscription&& other) noexcept {
    if (this != &other) {
        state_ = std::move(other.state_);
        id_ = std::exchange(other.id_, 0);
    }
    return *this;
}

void Subscription::cancel() {
    if (const std::shared_ptr<BusState> state = state_.lock()) {
        std::vector<Entry>& entries = state->entries;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].id == id_) {
                entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        }
    }
    state_.reset();
    id_ = 0;
}

bool Subscription::active() const {
    const std::shared_ptr<BusState> state = state_.lock();
    return state != nullptr && find(*state, id_) != nullptr;
}

Bus::Bus() : state_(std::make_shared<BusState>()) {}

Bus::~Bus() = default;

Subscription Bus::subscribe(const std::string& pattern, Handler handler, int priority) {
    std::vector<Entry>& entries = state_->entries;
    const std::uint64_t id = state_->next_id++;
    auto place = entries.begin();
    while (place != entries.end() && place->priority > priority) ++place;
    entries.insert(place, Entry{id, pattern, priority, std::move(handler)});
    return Subscription(state_, id);
}

std::size_t Bus::publish(const Event& event) {
    const std::shared_ptr<BusState> state = state_;
    return deliver(*state, event);
}

std::size_t Bus::subscriber_count() const { return state_->entries.size(); }
