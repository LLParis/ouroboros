#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "event_bus.hpp"
#include "mini_test.hpp"
#include "small_fn.hpp"

static std::string long_text(int i) { return "text that is too long for a small string buffer " + std::to_string(i); }

TEST(calls_what_it_wraps) {
    SmallFn<int(int, int)> add = [](int a, int b) { return a + b; };
    CHECK_EQ(add(2, 3), 5);
    int total = 0;
    SmallFn<void(int)> accumulate = [&total](int x) { total += x; };
    accumulate(4);
    accumulate(6);
    CHECK_EQ(total, 10);
    SmallFn<std::size_t(const std::string&)> length = &std::string::size;
    CHECK_EQ(length(std::string("abc")), std::size_t(3));
}

TEST(small_callables_live_inside_the_wrapper) {
    int x = 7;
    SmallFn<int()> small = [x] { return x; };
    CHECK(small.is_inline());
    std::array<char, 64> big{};
    big[5] = 9;
    SmallFn<int()> large = [big] { return static_cast<int>(big[5]); };
    CHECK(!large.is_inline());
    CHECK_EQ(small() + large(), 16);
}

TEST(an_empty_wrapper_throws_when_called) {
    SmallFn<int()> none;
    CHECK(!none);
    bool thrown = false;
    try {
        none();
    } catch (const std::bad_function_call&) {
        thrown = true;
    }
    CHECK(thrown);
    none = [] { return 1; };
    CHECK(static_cast<bool>(none));
    none.reset();
    CHECK(!none);
}

TEST(a_moved_wrapper_takes_the_callable_along) {
    const std::string text = long_text(1);
    SmallFn<std::string()> a = [text] { return text; };
    SmallFn<std::string()> b(std::move(a));
    CHECK(!a);
    CHECK_EQ(b(), text);
    SmallFn<std::string()> c;
    c = std::move(b);
    CHECK_EQ(c(), text);
}

TEST(the_bus_delivers_in_subscription_order) {
    EventBus bus;
    std::vector<int> seen;
    bus.subscribe("tick", [&seen](const Event& e) { seen.push_back(e.value); });
    EventBus::Token second = bus.subscribe("tick", [&seen](const Event& e) { seen.push_back(e.value * 10); });
    bus.subscribe("tock", [&seen](const Event&) { seen.push_back(-1); });
    CHECK_EQ(bus.publish({"tick", 3}), std::size_t(2));
    CHECK(seen == (std::vector<int>{3, 30}));
    CHECK(bus.unsubscribe(second));
    CHECK(!bus.unsubscribe(second));
    CHECK_EQ(bus.publish({"tick", 4}), std::size_t(1));
    CHECK_EQ(bus.subscriber_count("tick"), std::size_t(1));
    CHECK_EQ(bus.publish({"nobody", 1}), std::size_t(0));
}

TEST(copies_of_a_large_callable_are_independent) {
    std::array<int, 20> table{};
    table[3] = 5;
    SmallFn<int(int)> a = [table](int i) mutable { return ++table[i]; };
    SmallFn<int(int)> b = a;
    CHECK_EQ(a(3), 6);
    CHECK_EQ(a(3), 7);
    CHECK_EQ(b(3), 6);
    SmallFn<int(int)> c;
    c = b;
    CHECK_EQ(c(3), 7);
    CHECK_EQ(b(3), 7);
}

TEST(a_handler_can_unsubscribe_itself) {
    EventBus bus;
    std::vector<std::string> log;
    EventBus::Token token = 0;
    const std::string name = long_text(7);
    token = bus.subscribe("once", [&bus, &log, &token, name](const Event&) {
        bus.unsubscribe(token);
        log.push_back(name);
    });
    bus.subscribe("once", [&log](const Event&) { log.push_back("second"); });
    CHECK_EQ(bus.publish({"once", 1}), std::size_t(2));
    CHECK_EQ(bus.publish({"once", 2}), std::size_t(1));
    CHECK(log == (std::vector<std::string>{name, "second", "second"}));
}

TEST(a_wrapper_can_be_given_a_new_callable) {
    const std::string first = long_text(1), second = long_text(2);
    SmallFn<std::string()> f = [first] { return first; };
    CHECK_EQ(f(), first);
    f = [second] { return second; };
    CHECK_EQ(f(), second);
    std::array<char, 80> big{};
    f = [big, first] { return first + big[0]; };
    f = [second] { return second; };
    CHECK_EQ(f(), second);
}

TEST(wrappers_work_inside_containers) {
    std::vector<SmallFn<int(int)>> steps;
    for (int k = 1; k <= 20; ++k) steps.push_back([k](int x) { return x + k; });
    const std::string tag = long_text(3);
    steps.push_back([tag](int x) { return x + static_cast<int>(tag.size()); });
    int value = 0;
    for (const auto& step : steps) value = step(value);
    CHECK_EQ(value, 210 + static_cast<int>(tag.size()));
    steps.erase(steps.begin(), steps.begin() + 19);
    CHECK_EQ(steps.front()(0), 20);
    CHECK(steps.front().is_inline());
}

TEST_MAIN

