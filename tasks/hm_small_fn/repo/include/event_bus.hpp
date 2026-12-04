#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "small_fn.hpp"

struct Event {
    std::string topic;
    int value = 0;
};

// Delivers events to handlers by topic.
//
// Tokens. subscribe() returns a token that names that subscription. Tokens
// are never zero and no token is ever handed out twice by the same bus, not
// even after its subscription is gone.
//
// Delivery. publish() calls the handlers that are subscribed to the event's
// topic, in the order in which they subscribed, and returns how many it
// called. Handlers may call subscribe(), unsubscribe() and publish() on the
// same bus while they run. For each publish:
//  - a handler subscribed after that publish began is not called by it;
//  - a handler unsubscribed before its turn came is not called by it;
//  - a handler that is unsubscribed while it is running, by itself or by a
//    publish it started, runs to its end undisturbed: its callable, and
//    everything the callable owns, stays alive until the handler has
//    returned;
//  - once no publish is in progress, the bus holds no callable of a handler
//    that is no longer subscribed;
//  - if a handler throws, the exception leaves publish(), the handlers after
//    it are not called, and the bus works as before afterwards.
class EventBus {
public:
    using Handler = SmallFn<void(const Event&)>;
    using Token = std::uint64_t;

    // Throws std::invalid_argument, changing nothing, for an empty handler.
    Token subscribe(std::string topic, Handler handler);

    // Ends a subscription. Returns false, changing nothing, when the token
    // does not name a current subscription.
    bool unsubscribe(Token token);

    std::size_t publish(const Event& event);

    // Number of current subscriptions to the topic.
    std::size_t subscriber_count(const std::string& topic) const;

private:
    struct Entry {
        Token token;
        std::string topic;
        Handler handler;
        bool active = true;
    };

    void sweep();

    std::vector<std::unique_ptr<Entry>> entries_;
    Token last_token_ = 0;
    int depth_ = 0;  // publishes in progress
};

