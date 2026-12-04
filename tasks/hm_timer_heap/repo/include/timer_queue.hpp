#pragma once
#include <cstddef>
#include <functional>

#include "handle_heap.hpp"

// Timers that fire when a clock, moved forward by the caller, reaches them.
//
// Firing order. run_until() fires timers in order of their due time. Timers
// with the same due time fire in the order in which they were given that due
// time (by being scheduled, rescheduled, or, for a repeating timer, by having
// fired).
//
// Callbacks. A callback receives the queue and may call any member on it
// except run_until(). Whatever it does, the callable that is running, and
// everything it owns, stays alive until it returns; that includes cancelling
// its own timer. A timer that a callback makes due at or before the time
// being run to fires in the same run_until(). A timer that a callback
// cancels does not fire.
//
// Ids. An id names its timer until the timer is cancelled or, for a one-shot
// timer, until it has fired; afterwards the id names nothing, for good, and
// cancel() and reschedule() return false for it.
class TimerQueue {
public:
    using Id = Handle;
    using Callback = std::function<void(TimerQueue&)>;

    // A timer that fires once. A due time at or before now() is allowed; the
    // timer fires on the next run. Throws std::invalid_argument for an empty
    // callback.
    Id schedule(long at, Callback callback);

    // A timer that fires at first, and then again each time period more has
    // passed since its previous due time, until it is cancelled. A run that
    // moves the clock far ahead fires it once for every due time reached.
    // Throws std::invalid_argument for an empty callback or period < 1.
    Id schedule_every(long first, long period, Callback callback);

    bool cancel(Id id);
    // Gives the timer a new due time. A repeating timer keeps its period.
    bool reschedule(Id id, long at);

    // Moves the clock to now and fires everything that is due. Returns the
    // number of callbacks it ran. Throws std::invalid_argument, changing
    // nothing, when now is earlier than now().
    std::size_t run_until(long now);

    long now() const { return now_; }
    std::size_t pending() const { return heap_.size(); }
    // Stores the earliest due time in at; false when no timer is pending.
    bool next_due(long& at) const;

private:
    struct Timer {
        long at;
        long period;  // 0 for a one-shot timer
        Callback callback;
    };
    struct Earlier {
        bool operator()(const Timer& a, const Timer& b) const { return a.at < b.at; }
    };

    HandleHeap<Timer, Earlier> heap_;
    long now_ = 0;
};

