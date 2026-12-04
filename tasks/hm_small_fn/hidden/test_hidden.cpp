#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "event_bus.hpp"
#include "mini_test.hpp"
#include "small_fn.hpp"

// A callable that counts how many of its kind exist. Pad chooses the size.
template <std::size_t Pad>
struct Probe {
    static inline int live = 0;
    static inline int copies_until_throw = -1;
    int value;
    int* box;  // owned, so a lost or doubly destroyed Probe shows up
    char pad[Pad] = {};
    explicit Probe(int v) : value(v), box(new int(v)) { ++live; }
    Probe(const Probe& o) : value(o.value), box(nullptr) {
        if (copies_until_throw == 0) throw std::runtime_error("probe copy");
        if (copies_until_throw > 0) --copies_until_throw;
        box = new int(*o.box);
        ++live;
    }
    Probe(Probe&& o) noexcept : value(o.value), box(o.box) {
        o.box = nullptr;
        ++live;
    }
    ~Probe() {
        delete box;
        --live;
    }
    int operator()() const { return *box; }
};
using Small = Probe<1>;
using Large = Probe<100>;
using Fn = SmallFn<int()>;

static int live_probes() { return Small::live + Large::live; }

TEST(copies_share_nothing) {
    {
        Fn small = Small(1), large = Large(2);
        CHECK(small.is_inline());
        CHECK(!large.is_inline());
        Fn a = small, b = large;
        CHECK(a.is_inline());
        CHECK(!b.is_inline());
        CHECK(b.target_address() != large.target_address());
        CHECK_EQ(live_probes(), 4);
        large.reset();
        small.reset();
        CHECK_EQ(live_probes(), 2);
        CHECK_EQ(a() + b(), 3);
        std::vector<Fn> many(6, b);
        CHECK_EQ(Large::live, 7);
    }
    CHECK_EQ(live_probes(), 0);
}

TEST(a_new_callable_replaces_the_old_one_exactly_once) {
    {
        Fn f = Small(1);
        f = Large(2);
        CHECK_EQ(live_probes(), 1);
        CHECK_EQ(f(), 2);
        f = Large(3);
        CHECK_EQ(live_probes(), 1);
        f = Small(4);
        CHECK(f.is_inline());
        CHECK_EQ(live_probes(), 1);
        CHECK_EQ(f(), 4);
        const Small named(5);
        f = named;
        CHECK_EQ(live_probes(), 2);
        f.reset();
        f.reset();
        CHECK_EQ(live_probes(), 1);
    }
    CHECK_EQ(live_probes(), 0);
}

struct alignas(64) Wide {
    char bytes[64] = {};
    int operator()() const { return 64; }
};
struct alignas(16) Sixteen {
    char bytes[16] = {};
    int operator()() const { return 16; }
};
struct Exactly32 {
    char bytes[32] = {};
    int operator()() const { return 32; }
};
struct Just33 {
    char bytes[33] = {};
    int operator()() const { return 33; }
};
struct ShakyMove {
    int v = 5;
    ShakyMove() = default;
    ShakyMove(const ShakyMove&) = default;
    ShakyMove(ShakyMove&& o) : v(o.v) {}  // may throw as far as the compiler knows
    int operator()() const { return v; }
};

TEST(placement_follows_the_rule_exactly) {
    Fn a = Exactly32(), b = Just33(), c = Sixteen(), d = Wide(), e = ShakyMove();
    CHECK(a.is_inline());
    CHECK(!b.is_inline());
    CHECK(!c.is_inline());
    CHECK(!d.is_inline());
    CHECK(!e.is_inline());
    CHECK_EQ(reinterpret_cast<std::uintptr_t>(c.target_address()) % 16, std::uintptr_t(0));
    CHECK_EQ(reinterpret_cast<std::uintptr_t>(d.target_address()) % 64, std::uintptr_t(0));
    CHECK_EQ(a() + b() + c() + d() + e(), 32 + 33 + 16 + 64 + 5);
    Fn d2 = d, d3 = std::move(d);
    CHECK_EQ(reinterpret_cast<std::uintptr_t>(d2.target_address()) % 64, std::uintptr_t(0));
    CHECK_EQ(d2() + d3(), 128);
    CHECK(FnStorage::fits_inline(32, 8, true));
    CHECK(!FnStorage::fits_inline(32, 8, false));
    CHECK(!FnStorage::fits_inline(8, 16, true));
    CHECK(Fn().target_address() == nullptr);
}

TEST(copy_assignment_is_strong_and_handles_itself) {
    {
        Fn target = Large(1), source = Large(2);
        Large::copies_until_throw = 0;
        bool thrown = false;
        try {
            target = source;
        } catch (const std::runtime_error&) {
            thrown = true;
        }
        Large::copies_until_throw = -1;
        CHECK(thrown);
        CHECK(static_cast<bool>(target));
        CHECK_EQ(target(), 1);
        CHECK_EQ(live_probes(), 2);
        Fn& same = target;
        target = same;
        CHECK_EQ(target(), 1);
        Fn small = Small(3);
        Fn& same_small = small;
        small = same_small;
        CHECK_EQ(small(), 3);
        CHECK_EQ(live_probes(), 3);
        target = small;
        CHECK(target.is_inline());
        CHECK_EQ(target(), 3);
        target = Fn();
        CHECK(!target);
        CHECK_EQ(live_probes(), 2);
    }
    CHECK_EQ(live_probes(), 0);
}

TEST(moves_hand_over_and_leave_the_source_empty) {
    {
        Fn large = Large(1), small = Small(2);
        const void* where = large.target_address();
        Fn a = std::move(large);
        CHECK(!large);
        CHECK(a.target_address() == where);
        Fn b;
        b = std::move(a);
        CHECK(!a);
        CHECK(b.target_address() == where);
        Fn c = std::move(small);
        CHECK(!small);
        CHECK_EQ(live_probes(), 2);
        Fn& same_b = b;
        b = std::move(same_b);
        Fn& same_c = c;
        c = std::move(same_c);
        CHECK(static_cast<bool>(b) && static_cast<bool>(c));
        CHECK_EQ(b() + c(), 3);
        CHECK_EQ(live_probes(), 2);
        b.swap(c);
        CHECK_EQ(b(), 2);
        CHECK_EQ(c(), 1);
        c.swap(c);
        CHECK_EQ(c(), 1);
        large = std::move(c);
        CHECK_EQ(large(), 1);
    }
    CHECK_EQ(live_probes(), 0);
}

static int seven() { return 7; }
struct Holder {
    int v = 9;
    int get() const { return v; }
};

TEST(null_pointers_make_empty_wrappers) {
    int (*none)() = nullptr;
    Fn a = none;
    CHECK(!a);
    Fn b = &seven;
    CHECK_EQ(b(), 7);
    b = none;
    CHECK(!b);
    bool thrown = false;
    try {
        b();
    } catch (const std::bad_function_call&) {
        thrown = true;
    }
    CHECK(thrown);
    int (Holder::*no_member)() const = nullptr;
    SmallFn<int(const Holder&)> m = no_member;
    CHECK(!m);
    m = &Holder::get;
    CHECK_EQ(m(Holder{}), 9);
}

TEST(arguments_and_results_pass_through) {
    SmallFn<std::unique_ptr<int>(std::unique_ptr<int>)> bump = [](std::unique_ptr<int> p) {
        ++*p;
        return p;
    };
    CHECK_EQ(*bump(std::make_unique<int>(4)), 5);
    int counter = 0;
    SmallFn<int&()> ref = [&counter]() -> int& { return counter; };
    ref() = 12;
    CHECK_EQ(counter, 12);
    SmallFn<void(std::string&)> append = [](std::string& s) { s += "!"; };
    std::string text = "hey";
    append(text);
    CHECK_EQ(text, std::string("hey!"));
}

TEST(handlers_can_unsubscribe_each_other_during_a_publish) {
    EventBus bus;
    std::vector<int> log;
    {
        EventBus::Token t1 = 0, t2 = 0, t3 = 0;
        t1 = bus.subscribe("x", [&, keep = Large(1)](const Event&) {
            bus.unsubscribe(t1);
            bus.unsubscribe(t3);
            log.push_back(keep());
        });
        t2 = bus.subscribe("x", [&, keep = Large(2)](const Event&) { log.push_back(keep()); });
        t3 = bus.subscribe("x", [&, keep = Large(3)](const Event&) { log.push_back(keep()); });
        bus.subscribe("x", [&, keep = Large(4)](const Event&) {
            log.push_back(keep());
            bus.unsubscribe(t2);
        });
        CHECK_EQ(Large::live, 4);
        CHECK_EQ(bus.publish({"x", 0}), std::size_t(3));
        CHECK(log == (std::vector<int>{1, 2, 4}));
        CHECK_EQ(Large::live, 1);
        CHECK_EQ(bus.subscriber_count("x"), std::size_t(1));
        CHECK_EQ(bus.publish({"x", 0}), std::size_t(1));
        CHECK(!bus.unsubscribe(t1));
        CHECK(!bus.unsubscribe(t2));
    }
}

TEST(a_handler_subscribed_during_a_publish_waits_for_the_next) {
    EventBus bus;
    std::vector<int> log;
    int round = 0;
    bus.subscribe("grow", [&](const Event&) {
        const int mine = ++round;
        for (int k = 0; k < 20; ++k) bus.subscribe("grow", [&log, mine](const Event&) { log.push_back(mine); });
        log.push_back(0);
    });
    CHECK_EQ(bus.publish({"grow", 0}), std::size_t(1));
    CHECK(log == (std::vector<int>{0}));
    CHECK_EQ(bus.subscriber_count("grow"), std::size_t(21));
    log.clear();
    CHECK_EQ(bus.publish({"grow", 0}), std::size_t(21));
    CHECK_EQ(log.size(), std::size_t(21));
    CHECK_EQ(bus.subscriber_count("grow"), std::size_t(41));
}

TEST(tokens_are_never_reused) {
    EventBus bus;
    std::vector<int> log;
    EventBus::Token a = bus.subscribe("t", [&](const Event&) { log.push_back(1); });
    EventBus::Token b = bus.subscribe("t", [&](const Event&) { log.push_back(2); });
    CHECK(a != 0 && b != 0 && a != b);
    CHECK(bus.unsubscribe(a));
    EventBus::Token c = bus.subscribe("t", [&](const Event&) { log.push_back(3); });
    CHECK(c != a && c != b);
    CHECK(!bus.unsubscribe(a));
    CHECK(bus.unsubscribe(b));
    CHECK(!bus.unsubscribe(b));
    bus.publish({"t", 0});
    CHECK(log == (std::vector<int>{3}));
    CHECK(!bus.unsubscribe(0));
    CHECK(!bus.unsubscribe(987654));
    bool thrown = false;
    try {
        bus.subscribe("t", EventBus::Handler());
    } catch (const std::invalid_argument&) {
        thrown = true;
    }
    CHECK(thrown);
    CHECK_EQ(bus.subscriber_count("t"), std::size_t(1));
}

TEST(a_throwing_handler_leaves_the_bus_working) {
    EventBus bus;
    std::vector<int> log;
    EventBus::Token first = bus.subscribe("e", [&](const Event& e) {
        log.push_back(1);
        if (e.value == 13) {
            bus.unsubscribe(first);
            throw std::runtime_error("unlucky");
        }
    });
    bus.subscribe("e", [&, keep = Large(2)](const Event&) { log.push_back(keep()); });
    bool thrown = false;
    try {
        bus.publish({"e", 13});
    } catch (const std::runtime_error&) {
        thrown = true;
    }
    CHECK(thrown);
    CHECK(log == (std::vector<int>{1}));
    CHECK_EQ(bus.subscriber_count("e"), std::size_t(1));
    CHECK_EQ(bus.publish({"e", 1}), std::size_t(1));
    EventBus::Token late = bus.subscribe("e", [&](const Event&) { log.push_back(3); });
    CHECK(bus.unsubscribe(late));
    CHECK(log == (std::vector<int>{1, 2}));
}

TEST(nested_publishes_keep_running_handlers_alive) {
    EventBus bus;
    std::vector<int> log;
    {
        EventBus::Token outer = 0;
        outer = bus.subscribe("outer", [&, keep = Large(10)](const Event&) {
            bus.publish({"inner", 0});
            log.push_back(keep());
        });
        bus.subscribe("inner", [&](const Event&) {
            bus.unsubscribe(outer);
            log.push_back(20);
        });
        CHECK_EQ(bus.publish({"outer", 0}), std::size_t(1));
        CHECK(log == (std::vector<int>{20, 10}));
        CHECK_EQ(Large::live, 0);
        CHECK_EQ(bus.publish({"outer", 0}), std::size_t(0));
        CHECK_EQ(bus.publish({"inner", 0}), std::size_t(1));
    }
}

TEST(random_wrapper_traffic_matches_a_model) {
    std::mt19937 gen(4242);
    {
        std::vector<Fn> fns(8);
        std::vector<int> model(8, -1);  // -1: empty
        for (int step = 0; step < 6000; ++step) {
            std::size_t i = gen() % 8, j = gen() % 8;
            switch (gen() % 8) {
                case 0:
                    fns[i] = Small(step);
                    model[i] = step;
                    break;
                case 1:
                    fns[i] = Large(step);
                    model[i] = step;
                    break;
                case 2:
                    fns[i] = fns[j];
                    model[i] = model[j];
                    break;
                case 3:
                    fns[i] = std::move(fns[j]);
                    if (i != j) {
                        model[i] = model[j];
                        model[j] = -1;
                    }
                    break;
                case 4:
                    fns[i].swap(fns[j]);
                    std::swap(model[i], model[j]);
                    break;
                case 5:
                    fns[i].reset();
                    model[i] = -1;
                    break;
                case 6: {
                    Fn copy(fns[j]);
                    Fn moved(std::move(copy));
                    fns[i] = std::move(moved);
                    model[i] = model[j];
                    break;
                }
                default:
                    break;
            }
            int alive = 0;
            for (std::size_t k = 0; k < 8; ++k) {
                CHECK_EQ(static_cast<bool>(fns[k]), model[k] != -1);
                if (fns[k]) CHECK_EQ(fns[k](), model[k]);
                alive += model[k] != -1;
            }
            CHECK_EQ(live_probes(), alive);
        }
    }
    CHECK_EQ(live_probes(), 0);
}

TEST_MAIN

