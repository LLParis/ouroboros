#include "asset.hpp"

#include <set>
#include <stdexcept>
#include <utility>

static int g_live = 0;

int Asset::live() { return g_live; }

Asset::Asset(std::string name, std::size_t bytes) : name_(std::move(name)), bytes_(bytes) { ++g_live; }

Asset::~Asset() { --g_live; }

void Asset::add_dependency(const Ref<Asset>& dep) {
    if (!dep) throw std::invalid_argument("Asset::add_dependency: empty");
    if (dep.get() == this || dep->depends_on(this)) throw std::invalid_argument("Asset::add_dependency: cycle");
    for (const Ref<Asset>& have : deps_) {
        if (have == dep) return;
    }
    deps_.push_back(dep);
}

static void collect(const Asset* from, std::set<const Asset*>& seen) {
    for (const Ref<Asset>& dep : from->dependencies()) {
        if (seen.insert(dep.get()).second) collect(dep.get(), seen);
    }
}

bool Asset::depends_on(const Asset* other) const {
    std::set<const Asset*> seen;
    collect(this, seen);
    return seen.count(other) != 0;
}

std::size_t Asset::total_bytes() const {
    std::set<const Asset*> seen;
    collect(this, seen);
    seen.insert(this);
    std::size_t total = 0;
    for (const Asset* a : seen) total += a->bytes();
    return total;
}

