#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "events.hpp"

namespace detail {
struct BusState;
}

// The handle of one subscription. Handles can be moved and cannot be copied.
//
//   - A default-constructed handle holds nothing.
//   - Destroying a handle, or calling cancel(), ends the subscription it
//     holds. Both do nothing on a handle that holds nothing.
//   - Moving transfers the subscription and leaves the source holding
//     nothing. A handle that is assigned to first ends the subscription it
//     held before, exactly as cancel() would.
//   - A handle may outlive its bus. Once the bus is gone the handle is
//     inactive, and cancelling or destroying it does nothing.
class Subscription {
public:
    Subscription() = default;
    ~Subscription();
    Subscription(Subscription&& other) noexcept;
    Subscription& operator=(Subscription&& other) noexcept;
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;

    void cancel();

    // True while the handle holds a subscription that is still being served.
    bool active() const;

private:
    friend class Bus;
    Subscription(std::weak_ptr<detail::BusState> state, std::uint64_t id) : state_(std::move(state)), id_(id) {}

    std::weak_ptr<detail::BusState> state_;
    std::uint64_t id_ = 0;
};

class Bus {
public:
    Bus();
    ~Bus();
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    // Starts a subscription. It lasts as long as the returned handle says.
    [[nodiscard]] Subscription subscribe(const std::string& pattern, Handler handler, int priority = 0);

    // Delivers the event by the rules of include/events.hpp.
    std::size_t publish(const Event& event);

    // Subscriptions that are being served right now.
    std::size_t subscriber_count() const;

private:
    std::shared_ptr<detail::BusState> state_;
};
