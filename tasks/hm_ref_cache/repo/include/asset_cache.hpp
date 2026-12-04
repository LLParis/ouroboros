#pragma once
#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <string>
#include <vector>

#include "asset.hpp"
#include "ref.hpp"

// Finds assets by name, loads them on demand and keeps the most recently used
// ones alive.
//
// Records. The cache has a record for a name from the first successful load
// of that name until purge() removes it. tracked() counts the records.
//
// Pins. The cache itself owns (through one Ref each) the assets used most
// recently through load(), at most capacity() of them. When there is one pin
// too many, the pin that was used least recently is dropped. A cache with
// capacity 0 never pins anything. Dropping a pin only gives up the cache's
// own Ref: an asset that somebody else still owns stays alive and stays
// known to the cache.
class AssetCache {
public:
    using Loader = std::function<Ref<Asset>(const std::string&)>;

    AssetCache(std::size_t capacity, Loader loader);

    // Returns the asset with this name. While an asset that this cache
    // loaded under the name is still alive, whoever keeps it alive, that
    // same object is returned and the loader is not called. Otherwise the
    // loader is called and its result is recorded under the name. In both
    // cases the asset becomes the most recently used pin.
    //
    // If the loader throws, the exception passes through; if it returns an
    // empty Ref, load throws std::runtime_error. In both cases the cache is
    // left exactly as it was before the call: records, pins, their order
    // and loads().
    Ref<Asset> load(const std::string& name);

    std::size_t capacity() const { return capacity_; }
    // Changes the capacity. Pins beyond the new capacity are dropped, least
    // recently used first.
    void set_capacity(std::size_t capacity);

    // Names of the pinned assets, most recently used first.
    std::vector<std::string> pinned_names() const;

    // True when an asset this cache loaded under the name is alive.
    bool alive(const std::string& name) const;
    // Number of names for which alive() is true.
    std::size_t alive_count() const;

    std::size_t tracked() const { return known_.size(); }
    // Removes every record whose asset is no longer alive and returns how
    // many it removed.
    std::size_t purge();

    // Drops every pin. Records stay.
    void clear() { pins_.clear(); }

    // Number of loader calls that produced an asset.
    std::size_t loads() const { return loads_; }

private:
    void touch(const Ref<Asset>& asset);

    std::size_t capacity_;
    Loader loader_;
    std::map<std::string, Weak<Asset>> known_;
    std::list<Ref<Asset>> pins_;  // most recently used first
    std::size_t loads_ = 0;
};

