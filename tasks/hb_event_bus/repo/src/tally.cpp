#include "tally.hpp"

Tally::Tally(Bus& bus, const std::string& pattern, int priority) {
    handle_ = bus.subscribe(
        pattern,
        [this](const Event& event) {
            Entry& entry = entries_[event.topic];
            ++entry.count;
            entry.sum += event.value;
        },
        priority);
}

int Tally::count(const std::string& topic) const {
    const auto found = entries_.find(topic);
    return found == entries_.end() ? 0 : found->second.count;
}

int Tally::sum(const std::string& topic) const {
    const auto found = entries_.find(topic);
    return found == entries_.end() ? 0 : found->second.sum;
}

int Tally::total() const {
    int all = 0;
    for (const auto& [topic, entry] : entries_) all += entry.count;
    return all;
}

std::vector<std::string> Tally::topics() const {
    std::vector<std::string> names;
    for (const auto& [topic, entry] : entries_) names.push_back(topic);
    return names;
}

std::string Tally::report() const {
    std::string out;
    for (const auto& [topic, entry] : entries_) {
        out += topic + ": " + std::to_string(entry.count) + " events, sum " + std::to_string(entry.sum) + "\n";
    }
    return out;
}
