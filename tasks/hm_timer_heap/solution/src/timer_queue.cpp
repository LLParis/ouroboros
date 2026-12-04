#include "timer_queue.hpp"

#include <stdexcept>
#include <utility>

TimerQueue::Id TimerQueue::schedule(long at, Callback callback) {
    if (!callback) throw std::invalid_argument("TimerQueue::schedule: empty callback");
    return heap_.push(Timer{at, 0, std::move(callback)});
}

TimerQueue::Id TimerQueue::schedule_every(long first, long period, Callback callback) {
    if (!callback || period < 1) throw std::invalid_argument("TimerQueue::schedule_every");
    return heap_.push(Timer{first, period, std::move(callback)});
}

bool TimerQueue::cancel(Id id) { return heap_.erase(id); }

bool TimerQueue::reschedule(Id id, long at) {
    const Timer* current = heap_.get(id);
    if (current == nullptr) return false;
    Timer moved = *current;
    moved.at = at;
    return heap_.update(id, std::move(moved));
}

std::size_t TimerQueue::run_until(long now) {
    if (now < now_) throw std::invalid_argument("TimerQueue::run_until: the clock cannot go back");
    now_ = now;
    std::size_t fired = 0;
    while (!heap_.empty() && heap_.top().at <= now_) {
        const Id id = heap_.top_handle();
        if (heap_.top().period > 0) {
            Timer next = heap_.top();
            Callback running = next.callback;
            next.at += next.period;
            heap_.update(id, std::move(next));
            running(*this);
        } else {
            Timer timer = heap_.pop();
            timer.callback(*this);
        }
        ++fired;
    }
    return fired;
}

bool TimerQueue::next_due(long& at) const {
    if (heap_.empty()) return false;
    at = heap_.top().at;
    return true;
}

