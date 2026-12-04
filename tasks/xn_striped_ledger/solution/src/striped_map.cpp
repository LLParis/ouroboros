#include "striped_map.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <stdexcept>
#include <unordered_map>

struct StripedMap::Impl {
    struct Stripe {
        mutable std::mutex mutex;
        std::unordered_map<std::int64_t, std::int64_t> items;
    };

    std::vector<Stripe> stripes;
    std::atomic<std::size_t> count{0};

    explicit Impl(std::size_t n) : stripes(n) {}

    std::size_t index_of(std::int64_t key) const {
        return static_cast<std::size_t>(static_cast<std::uint64_t>(key) % stripes.size());
    }
    Stripe& stripe_of(std::int64_t key) { return stripes[index_of(key)]; }
};

StripedMap::StripedMap(std::size_t stripes) {
    if (stripes == 0) throw std::invalid_argument("StripedMap: need at least one stripe");
    impl_ = std::make_unique<Impl>(stripes);
}

StripedMap::~StripedMap() = default;

bool StripedMap::insert(std::int64_t key, std::int64_t value) {
    Impl::Stripe& stripe = impl_->stripe_of(key);
    std::lock_guard<std::mutex> lock(stripe.mutex);
    const auto [it, added] = stripe.items.insert_or_assign(key, value);
    (void)it;
    if (added) ++impl_->count;
    return added;
}

std::optional<std::int64_t> StripedMap::get(std::int64_t key) const {
    Impl::Stripe& stripe = impl_->stripe_of(key);
    std::lock_guard<std::mutex> lock(stripe.mutex);
    const auto it = stripe.items.find(key);
    if (it == stripe.items.end()) return std::nullopt;
    return it->second;
}

bool StripedMap::erase(std::int64_t key) {
    Impl::Stripe& stripe = impl_->stripe_of(key);
    std::lock_guard<std::mutex> lock(stripe.mutex);
    if (stripe.items.erase(key) == 0) return false;
    --impl_->count;
    return true;
}

std::size_t StripedMap::size() const { return impl_->count; }

bool StripedMap::visit(std::int64_t key, const Visit& fn) {
    Impl::Stripe& stripe = impl_->stripe_of(key);
    std::lock_guard<std::mutex> lock(stripe.mutex);
    const auto it = stripe.items.find(key);
    if (it == stripe.items.end()) return false;
    fn(it->second);
    return true;
}

bool StripedMap::visit_pair(std::int64_t key1, std::int64_t key2, const VisitPair& fn) {
    if (key1 == key2) throw std::invalid_argument("visit_pair: the keys must differ");
    const std::size_t s1 = impl_->index_of(key1), s2 = impl_->index_of(key2);
    std::unique_lock<std::mutex> first, second;
    if (s1 == s2) {
        first = std::unique_lock<std::mutex>(impl_->stripes[s1].mutex);
    } else {
        // Always in increasing stripe order, whatever the argument order.
        first = std::unique_lock<std::mutex>(impl_->stripes[std::min(s1, s2)].mutex);
        second = std::unique_lock<std::mutex>(impl_->stripes[std::max(s1, s2)].mutex);
    }
    auto& items1 = impl_->stripes[s1].items;
    auto& items2 = impl_->stripes[s2].items;
    const auto it1 = items1.find(key1);
    const auto it2 = items2.find(key2);
    if (it1 == items1.end() || it2 == items2.end()) return false;
    fn(it1->second, it2->second);
    return true;
}

std::vector<std::pair<std::int64_t, std::int64_t>> StripedMap::snapshot() const {
    std::vector<std::unique_lock<std::mutex>> locks;
    locks.reserve(impl_->stripes.size());
    for (const Impl::Stripe& stripe : impl_->stripes) locks.emplace_back(stripe.mutex);
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const Impl::Stripe& stripe : impl_->stripes) out.insert(out.end(), stripe.items.begin(), stripe.items.end());
    std::sort(out.begin(), out.end());
    return out;
}

void StripedMap::clear() {
    std::vector<std::unique_lock<std::mutex>> locks;
    locks.reserve(impl_->stripes.size());
    for (Impl::Stripe& stripe : impl_->stripes) locks.emplace_back(stripe.mutex);
    for (Impl::Stripe& stripe : impl_->stripes) stripe.items.clear();
    impl_->count = 0;
}

