#include "asset_cache.hpp"

#include <stdexcept>
#include <utility>

AssetCache::AssetCache(std::size_t capacity, Loader loader) : capacity_(capacity), loader_(std::move(loader)) {}

Ref<Asset> AssetCache::load(const std::string& name) {
    Ref<Asset> asset;
    auto found = known_.find(name);
    if (found != known_.end()) asset = found->second.lock();
    if (!asset) {
        asset = loader_(name);
        if (!asset) throw std::runtime_error("AssetCache::load: loader returned nothing");
        known_[name] = Weak<Asset>(asset);
        ++loads_;
    }
    touch(asset);
    return asset;
}

void AssetCache::touch(const Ref<Asset>& asset) {
    for (auto it = pins_.begin(); it != pins_.end(); ++it) {
        if (*it == asset) {
            pins_.erase(it);
            break;
        }
    }
    if (capacity_ == 0) return;
    pins_.push_front(asset);
    while (pins_.size() > capacity_) pins_.pop_back();
}

void AssetCache::set_capacity(std::size_t capacity) {
    capacity_ = capacity;
    while (pins_.size() > capacity_) pins_.pop_back();
}

std::vector<std::string> AssetCache::pinned_names() const {
    std::vector<std::string> names;
    for (const Ref<Asset>& pin : pins_) names.push_back(pin->name());
    return names;
}

bool AssetCache::alive(const std::string& name) const {
    auto found = known_.find(name);
    return found != known_.end() && !found->second.expired();
}

std::size_t AssetCache::alive_count() const {
    std::size_t count = 0;
    for (const auto& entry : known_) {
        if (!entry.second.expired()) ++count;
    }
    return count;
}

std::size_t AssetCache::purge() {
    std::size_t removed = 0;
    for (auto it = known_.begin(); it != known_.end();) {
        if (it->second.expired()) {
            it = known_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

