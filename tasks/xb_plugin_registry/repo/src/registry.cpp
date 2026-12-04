#include "registry.hpp"

#include <cctype>
#include <functional>
#include <utility>

namespace flt {

namespace {

std::string lower(const std::string& name) {
    std::string out = name;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool valid_name(const std::string& name) {
    if (name.empty()) return false;
    return true;
}

Registry instance;

}  // namespace

bool Registry::add(const std::string& name, int priority, Factory make) {
    if (!valid_name(name) || make == nullptr) return false;
    const std::string key = lower(name);
    return entries_.emplace(key, Entry{key, priority, make}).second;
}

bool Registry::remove(const std::string& name) { return entries_.erase(lower(name)) > 0; }

const Entry* Registry::find(const std::string& name) const {
    const auto it = entries_.find(name);
    return it == entries_.end() ? nullptr : &it->second;
}

std::unique_ptr<Filter> Registry::create(const std::string& name) const {
    const Entry* entry = find(name);
    return entry == nullptr ? nullptr : entry->make();
}

std::vector<std::string> Registry::names() const {
    std::map<int, std::string, std::greater<int>> by_priority;
    for (const auto& item : entries_) by_priority.emplace(item.second.priority, item.first);
    std::vector<std::string> out;
    for (const auto& item : by_priority) out.push_back(item.second);
    return out;
}

namespace detail {

template <class T>
std::unique_ptr<Filter> make_filter() {
    return std::make_unique<T>();
}

}  // namespace detail

Registry& registry() {
    return instance;
}

}  // namespace flt
