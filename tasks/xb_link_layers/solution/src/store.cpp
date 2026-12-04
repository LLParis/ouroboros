#include "store.hpp"

#include "query.hpp"

namespace kv {

bool Store::put(const std::string& key, const std::string& value) {
    if (!key_ok(key)) return false;
    const std::string stored = trim(value);
    const auto it = items_.find(key);
    if (it != items_.end() && it->second == stored) return true;
    items_[key] = stored;
    ++revision_;
    return true;
}

const std::string* Store::get(const std::string& key) const {
    const auto it = items_.find(key);
    return it == items_.end() ? nullptr : &it->second;
}

bool Store::erase(const std::string& key) {
    if (items_.erase(key) == 0) return false;
    ++revision_;
    return true;
}

std::vector<std::string> Store::keys() const {
    std::vector<std::string> out;
    for (const auto& item : items_) out.push_back(item.first);
    return out;
}

std::string Store::snapshot(const std::string& format) const {
    const Exporter exporter = find_exporter(format.empty() ? default_format() : format);
    return exporter == nullptr ? "" : exporter(*this);
}

int Store::max_key() { return KV_MAX_KEY; }

}  // namespace kv
