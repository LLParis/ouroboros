#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "ref.hpp"

// A named blob that can keep other assets alive.
class Asset : public RefBase {
public:
    // Number of Asset objects that exist right now.
    static int live();

    Asset(std::string name, std::size_t bytes);
    ~Asset() override;

    const std::string& name() const { return name_; }
    std::size_t bytes() const { return bytes_; }

    // Makes this asset an owner of dep, so dep lives at least as long as this
    // asset. Adding a dependency it already has directly changes nothing.
    // Throws std::invalid_argument, and changes nothing, when dep is empty,
    // when dep is this asset, or when dep already depends on this asset,
    // directly or through any number of other assets: assets that own each
    // other in a ring could never be freed.
    void add_dependency(const Ref<Asset>& dep);

    // The direct dependencies in the order they were added.
    const std::vector<Ref<Asset>>& dependencies() const { return deps_; }

    // True when other can be reached from this asset by following one or
    // more dependencies.
    bool depends_on(const Asset* other) const;

    // bytes() of this asset plus bytes() of every asset it depends on,
    // directly or not, each asset counted once however many paths lead to it.
    std::size_t total_bytes() const;

private:
    std::string name_;
    std::size_t bytes_;
    std::vector<Ref<Asset>> deps_;
};

