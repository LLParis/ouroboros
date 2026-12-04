#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "bus.hpp"

// A clock that publishes events on a bus at set times.
//
//   S1  Time starts at 0 and only advance() moves it. schedule(delay, event)
//       makes the event due at now() + delay; a delay of zero or less makes
//       it due at now().
//   S2  advance(dt) publishes every scheduled event that is due at or before
//       now() + dt, earliest first, and events due at the same time in the
//       order in which they were scheduled.
//   S3  While an event is being delivered, now() is the time that event was
//       due. When advance returns, now() is the old time plus dt.
//   S4  Handlers may schedule. An event scheduled during advance() that is
//       due inside the span being advanced over is published by that same
//       call, at its place in the order of S2.
//   S5  pending() is the number of scheduled events not yet published.
class Scheduler {
public:
    explicit Scheduler(Bus& bus) : bus_(bus) {}

    long now() const { return now_; }
    void schedule(long delay, Event event);
    void advance(long dt);
    std::size_t pending() const { return items_.size(); }

private:
    struct Item {
        long due;
        std::uint64_t order;
        Event event;
    };

    Bus& bus_;
    long now_ = 0;
    std::uint64_t next_order_ = 0;
    std::vector<Item> items_;
};
