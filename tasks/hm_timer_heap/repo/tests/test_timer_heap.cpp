#include <stdexcept>
#include <string>
#include <vector>

#include "handle_heap.hpp"
#include "mini_test.hpp"
#include "timer_queue.hpp"

using Ints = std::vector<int>;

static Ints drain(HandleHeap<int>& heap) {
    Ints out;
    while (!heap.empty()) out.push_back(heap.pop());
    return out;
}

TEST(elements_come_out_smallest_first) {
    HandleHeap<int> heap;
    for (int v : {5, 3, 8, 1, 9, 2}) heap.push(v);
    CHECK_EQ(heap.size(), std::size_t(6));
    CHECK_EQ(heap.top(), 1);
    CHECK(drain(heap) == (Ints{1, 2, 3, 5, 8, 9}));
}

TEST(an_empty_heap_throws) {
    HandleHeap<int> heap;
    bool thrown = false;
    try {
        heap.pop();
    } catch (const std::out_of_range&) {
        thrown = true;
    }
    CHECK(thrown);
    CHECK(!heap.contains(Handle{}));
    CHECK(!heap.erase(Handle{}));
}

TEST(update_moves_an_element) {
    HandleHeap<int> heap;
    Handle h = heap.push(4);
    heap.push(6);
    heap.push(5);
    CHECK(heap.update(h, 9));
    CHECK_EQ(heap.top(), 5);
    CHECK_EQ(*heap.get(h), 9);
    CHECK(drain(heap) == (Ints{5, 6, 9}));
}

TEST(timers_fire_in_time_order) {
    TimerQueue q;
    Ints log;
    q.schedule(30, [&](TimerQueue&) { log.push_back(30); });
    q.schedule(10, [&](TimerQueue&) { log.push_back(10); });
    q.schedule(20, [&](TimerQueue&) { log.push_back(20); });
    CHECK_EQ(q.run_until(5), std::size_t(0));
    CHECK_EQ(q.run_until(25), std::size_t(2));
    CHECK(log == (Ints{10, 20}));
    long due = 0;
    CHECK(q.next_due(due));
    CHECK_EQ(due, 30L);
    CHECK_EQ(q.run_until(100), std::size_t(1));
    CHECK_EQ(q.pending(), std::size_t(0));
}

TEST(a_repeating_timer_fires_for_every_due_time) {
    TimerQueue q;
    Ints log;
    q.schedule_every(5, 10, [&](TimerQueue& self) { log.push_back(static_cast<int>(self.now())); });
    CHECK_EQ(q.run_until(4), std::size_t(0));
    CHECK_EQ(q.run_until(15), std::size_t(2));
    CHECK_EQ(q.run_until(40), std::size_t(2));
    CHECK(log == (Ints{15, 15, 40, 40}));
    CHECK_EQ(q.pending(), std::size_t(1));
}

TEST(erasing_through_a_handle_removes_that_element) {
    HandleHeap<int> heap;
    std::vector<Handle> handles;
    for (int v : {5, 3, 8, 1, 9, 2, 7}) handles.push_back(heap.push(v));
    CHECK_EQ(*heap.get(handles[2]), 8);
    CHECK(heap.erase(handles[2]));
    CHECK(heap.erase(handles[0]));
    CHECK_EQ(heap.size(), std::size_t(5));
    CHECK(drain(heap) == (Ints{1, 2, 3, 7, 9}));
}

TEST(a_handle_ends_with_its_element) {
    HandleHeap<int> heap;
    Handle old = heap.push(4);
    CHECK_EQ(heap.pop(), 4);
    CHECK(!heap.contains(old));
    Handle fresh = heap.push(7);
    CHECK_EQ(heap.slot_count(), std::size_t(1));
    CHECK(!(old == fresh));
    CHECK(!heap.contains(old));
    CHECK(!heap.erase(old));
    CHECK_EQ(heap.size(), std::size_t(1));
}

TEST(cancelled_timers_do_not_fire) {
    TimerQueue q;
    Ints log;
    TimerQueue::Id a = q.schedule(10, [&](TimerQueue&) { log.push_back(1); });
    TimerQueue::Id b = q.schedule(20, [&](TimerQueue&) { log.push_back(2); });
    q.schedule(30, [&](TimerQueue&) { log.push_back(3); });
    CHECK(q.cancel(a));
    CHECK(!q.cancel(a));
    CHECK(q.reschedule(b, 40));
    q.run_until(50);
    CHECK(log == (Ints{3, 2}));
    CHECK(!q.cancel(b));
}

TEST(a_callback_may_schedule_more_timers) {
    TimerQueue q;
    std::vector<std::string> log;
    q.schedule(10, [&log](TimerQueue& self) {
        for (int i = 0; i < 40; ++i) {
            self.schedule(100 + i, [&log, i](TimerQueue&) { log.push_back("late " + std::to_string(i)); });
        }
        log.push_back("first");
    });
    CHECK_EQ(q.run_until(50), std::size_t(1));
    CHECK(log == (std::vector<std::string>{"first"}));
    CHECK_EQ(q.pending(), std::size_t(40));
    CHECK_EQ(q.run_until(101), std::size_t(2));
    CHECK_EQ(log.back(), std::string("late 1"));
}

TEST_MAIN

