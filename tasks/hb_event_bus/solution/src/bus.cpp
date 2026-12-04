#include "bus.hpp"

#include <algorithm>
#include <deque>
#include <utility>
#include <vector>

namespace detail {

struct Entry {
    std::uint64_t id;
    std::string pattern;
    int priority;
    Handler handler;
};

struct BusState {
    std::vector<Entry> entries;
    std::uint64_t next_id = 1;
    bool delivering = false;
    std::deque<Event> waiting;
};

}  // namespace detail

namespace {

using detail::BusState;
using detail::Entry;

bool matches(const std::string& pattern, const std::string& topic) {
    if (pattern == "*") return true;
    if (pattern.size() > 2 && pattern.compare(pattern.size() - 2, 2, ".*") == 0) {
        const std::string prefix = pattern.substr(0, pattern.size() - 1);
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
    std::vector<std::uint64_t> ids;
    for (const Entry& entry : state.entries) {
        if (matches(entry.pattern, event.topic)) ids.push_back(entry.id);
    }
    std::size_t served = 0;
    for (const std::uint64_t id : ids) {
        const Entry* entry = find(state, id);
        if (entry == nullptr) continue;
        const Handler handler = entry->handler;
        handler(event);
        ++served;
    }
    return served;
}

}  // namespace

Subscription::~Subscription() {
    cancel();
}

Subscription::Subscription(Subscription&& other) noexcept
    : state_(std::move(other.state_)), id_(std::exchange(other.id_, 0)) {}

Subscription& Subscription::operator=(Subscription&& other) noexcept {
    if (this != &other) {
        cancel();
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
    while (place != entries.end() && place->priority >= priority) ++place;
    entries.insert(place, Entry{id, pattern, priority, std::move(handler)});
    return Subscription(state_, id);
}

std::size_t Bus::publish(const Event& event) {
    const std::shared_ptr<BusState> state = state_;
    if (state->delivering) {
        state->waiting.push_back(event);
        return 0;
    }
    struct Guard {
        BusState& state;
        ~Guard() {
            state.delivering = false;
            state.waiting.clear();
        }
    } guard{*state};
    state->delivering = true;
    const std::size_t served = deliver(*state, event);
    while (!state->waiting.empty()) {
        const Event next = state->waiting.front();
        state->waiting.pop_front();
        deliver(*state, next);
    }
    return served;
}

std::size_t Bus::subscriber_count() const { return state_->entries.size(); }
