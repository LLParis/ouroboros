#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "signal.hpp"

using Log = std::vector<int>;

TEST(a_handler_may_connect_handlers) {
    Signal s;
    std::vector<std::string> log;
    std::string name = "the first handler keeps this long string alive while it runs";
    s.connect([&s, &log, name](int v) {
        if (v == 1) {
            for (int i = 0; i < 40; ++i) s.connect([&log, i](int) { log.push_back("late" + std::to_string(i)); });
        }
        log.push_back(name);
    });
    s.connect([&log](int) { log.push_back("second"); });
    s.emit(1);
    CHECK_EQ(s.size(), std::size_t(42));
    CHECK(!s.emitting());
    CHECK(log == (std::vector<std::string>{name, "second"}));
    log.clear();
    s.emit(2);
    CHECK_EQ(log.size(), std::size_t(42));
    CHECK(log[0] == name);
    CHECK(log[1] == "second");
    CHECK(log[2] == "late0");
    CHECK(log[41] == "late39");
}

TEST(a_handler_may_disconnect_others) {
    Signal s;
    Log log;
    Signal::Id ids[5] = {};
    auto token = std::make_shared<int>(0);
    ids[0] = s.connect([&log](int) { log.push_back(0); });
    bool first = true;
    ids[1] = s.connect([&](int) {
        if (first) {
            first = false;
            CHECK(s.disconnect(ids[3]));
            CHECK(!s.disconnect(ids[3]));
            CHECK(s.disconnect(ids[0]));
            CHECK_EQ(s.size(), std::size_t(3));
        }
        log.push_back(1);
    });
    ids[2] = s.connect([&log](int) { log.push_back(2); });
    ids[3] = s.connect([&log, token](int) { log.push_back(3); });
    ids[4] = s.connect([&log](int) { log.push_back(4); });
    CHECK_EQ(token.use_count(), 2L);
    s.emit(0);
    CHECK(log == (Log{0, 1, 2, 4}));
    CHECK_EQ(token.use_count(), 1L);
    log.clear();
    s.emit(0);
    CHECK(log == (Log{1, 2, 4}));
    CHECK_EQ(s.size(), std::size_t(3));
}

TEST(disconnect_outside_emit_destroys_at_once) {
    Signal s;
    auto token = std::make_shared<int>(0);
    Signal::Id a = s.connect([token](int) {});
    Signal::Id b = s.connect([token](int) {});
    CHECK_EQ(token.use_count(), 3L);
    CHECK(s.disconnect(a));
    CHECK_EQ(token.use_count(), 2L);
    CHECK(!s.disconnect(0));
    CHECK(!s.disconnect(b + 100));
    Signal::Id c = s.connect([](int) {});
    CHECK(c > b);
    CHECK(a != 0);
    {
        Connection scoped = s.connect_scoped([token](int) {});
        CHECK_EQ(token.use_count(), 3L);
    }
    CHECK_EQ(token.use_count(), 2L);
}

TEST(a_throwing_handler_leaves_the_signal_usable) {
    Signal s;
    Log log;
    Signal::Id doomed = 0;
    s.connect([&](int v) {
        log.push_back(1);
        if (v == 13) {
            s.connect([&log](int) { log.push_back(9); });
            s.disconnect(doomed);
            throw std::runtime_error("handler failed");
        }
    });
    doomed = s.connect([&log](int) { log.push_back(2); });
    s.connect([&log](int) { log.push_back(3); });
    bool threw = false;
    try { s.emit(13); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
    CHECK(!s.emitting());
    CHECK(log == (Log{1}));
    CHECK_EQ(s.size(), std::size_t(3));
    log.clear();
    Signal::Id later = s.connect([&log](int) { log.push_back(10); });
    s.emit(0);
    CHECK(log == (Log{1, 3, 9, 10}));
    CHECK(s.disconnect(later));
    log.clear();
    s.emit(0);
    CHECK(log == (Log{1, 3, 9}));
}

TEST(nested_emits) {
    Signal s;
    Log log;
    Signal::Id temp = 0;
    s.connect([&](int v) {
        log.push_back(v);
        if (v == 1) {
            temp = s.connect([&log](int x) { log.push_back(100 + x); });
            s.emit(2);
            CHECK(s.emitting());
        }
    });
    s.connect([&](int v) {
        log.push_back(10 * v);
        if (v == 2) {
            Signal::Id gone = s.connect([&log](int) { log.push_back(-1); });
            CHECK(s.disconnect(gone));
            CHECK(!s.disconnect(gone));
        }
    });
    s.emit(1);
    CHECK(log == (Log{1, 2, 20, 10}));
    CHECK_EQ(s.size(), std::size_t(3));
    log.clear();
    s.emit(3);
    CHECK(log == (Log{3, 30, 103}));
    CHECK(s.disconnect(temp));
}

TEST(a_one_shot_handler_that_emits) {
    Signal s;
    Log log;
    Signal::Id once = 0;
    once = s.connect_once([&](int v) {
        log.push_back(v);
        CHECK_EQ(s.size(), std::size_t(1));
        CHECK(!s.disconnect(once));
        if (v < 3) s.emit(v + 1);
    });
    s.connect([&log](int v) { log.push_back(-v); });
    s.emit(1);
    CHECK(log == (Log{1, -2, -1}));
    CHECK_EQ(s.size(), std::size_t(1));
    log.clear();
    s.emit(5);
    CHECK(log == (Log{-5}));
}

TEST(a_one_shot_handler_that_throws_is_spent) {
    Signal s;
    Log log;
    auto token = std::make_shared<int>(0);
    s.connect_once([&log, token](int) {
        log.push_back(1);
        throw std::runtime_error("once");
    });
    s.connect([&log](int) { log.push_back(2); });
    bool threw = false;
    try { s.emit(0); } catch (const std::runtime_error&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(s.size(), std::size_t(1));
    CHECK_EQ(token.use_count(), 1L);
    s.emit(0);
    CHECK(log == (Log{1, 2}));
}

TEST(a_connection_may_outlive_its_signal) {
    Log log;
    Connection c;
    {
        Signal s;
        c = s.connect_scoped([&log](int v) { log.push_back(v); });
        s.emit(1);
        CHECK(c.connected());
    }
    CHECK(!c.connected());
    CHECK(c.id() != 0);
    CHECK(!c.disconnect());
    CHECK_EQ(c.id(), Hub::Id(0));
    CHECK(log == (Log{1}));
    Connection d;
    {
        Signal s;
        d = s.connect_scoped([](int) {});
    }
}

TEST(connected_follows_the_handler) {
    Signal s;
    Connection a = s.connect_scoped([](int) {});
    CHECK(a.connected());
    CHECK(s.disconnect(a.id()));
    CHECK(!a.connected());
    CHECK(!a.disconnect());
    Hub::Id once = s.connect_once([](int) {});
    Connection b(std::weak_ptr<Hub>(), once);
    CHECK(!b.connected());
    b.release();
    Connection c = s.connect_scoped([](int) {});
    Signal::Id cid = c.id();
    Connection later;
    s.connect([&](int) {
        CHECK(s.disconnect(cid));
        CHECK(!c.connected());
        later = s.connect_scoped([](int) {});
        CHECK(later.connected());
    });
    s.emit(0);
    CHECK(!c.connected());
    CHECK(later.connected());
    CHECK_EQ(s.size(), std::size_t(2));
    CHECK_EQ(c.release(), cid);
    CHECK_EQ(c.release(), Hub::Id(0));
}

TEST(move_assignment_of_connections) {
    Signal s;
    Log log;
    Connection a = s.connect_scoped([&log](int) { log.push_back(1); });
    Connection b = s.connect_scoped([&log](int) { log.push_back(2); });
    Signal::Id bid = b.id();
    a = std::move(b);
    CHECK_EQ(s.size(), std::size_t(1));
    CHECK_EQ(a.id(), bid);
    CHECK_EQ(b.id(), Hub::Id(0));
    CHECK(!b.connected());
    s.emit(0);
    CHECK(log == (Log{2}));
    Connection& same = a;
    a = std::move(same);
    CHECK(a.connected());
    CHECK_EQ(a.id(), bid);
    s.emit(0);
    CHECK(log == (Log{2, 2}));
    a = Connection();
    CHECK_EQ(s.size(), std::size_t(0));
}

TEST(a_moved_from_signal_is_a_new_signal) {
    Signal a;
    Log log;
    Signal::Id id = a.connect([&log](int v) { log.push_back(v); });
    Connection c = a.connect_scoped([&log](int v) { log.push_back(10 * v); });
    Signal b(std::move(a));
    CHECK_EQ(a.size(), std::size_t(0));
    CHECK(!a.emitting());
    a.emit(9);
    CHECK(log.empty());
    CHECK(!a.disconnect(id));
    CHECK(!a.disconnect(c.id()));
    a.connect([&log](int) { log.push_back(-1); });
    CHECK_EQ(a.size(), std::size_t(1));
    CHECK_EQ(b.size(), std::size_t(2));
    b.emit(1);
    CHECK(log == (Log{1, 10}));
    CHECK(c.connected());
    CHECK(c.disconnect());
    CHECK(b.disconnect(id));
    CHECK_EQ(b.size(), std::size_t(0));
    a.emit(0);
    CHECK(log == (Log{1, 10, -1}));
}

TEST(move_assignment_of_signals) {
    Signal a, b;
    Log log;
    auto token = std::make_shared<int>(0);
    Connection old = a.connect_scoped([token](int) {});
    b.connect([&log](int v) { log.push_back(v); });
    a = std::move(b);
    CHECK_EQ(token.use_count(), 1L);
    CHECK(!old.connected());
    CHECK_EQ(a.size(), std::size_t(1));
    CHECK_EQ(b.size(), std::size_t(0));
    b.connect([&log](int v) { log.push_back(-v); });
    a.emit(3);
    b.emit(4);
    CHECK(log == (Log{3, -4}));
    Signal& same = a;
    a = std::move(same);
    CHECK_EQ(a.size(), std::size_t(1));
    a.emit(5);
    CHECK(log == (Log{3, -4, 5}));
}

TEST(many_handlers_churn) {
    Signal s;
    Log log;
    std::vector<Connection> held;
    for (int round = 0; round < 50; ++round) {
        for (int i = 0; i < 5; ++i) held.push_back(s.connect_scoped([&log, round](int) { log.push_back(round); }));
        s.connect_once([&](int) {
            if (!held.empty()) held.erase(held.begin());
            held.push_back(s.connect_scoped([&log](int) { log.push_back(-1); }));
        });
        std::size_t before = s.size();
        log.clear();
        s.emit(0);
        CHECK_EQ(log.size(), before - 1);
        CHECK_EQ(s.size(), before - 1);
        CHECK_EQ(s.size(), held.size());
        if (round % 7 == 0) held.erase(held.begin() + static_cast<std::ptrdiff_t>(held.size() / 2), held.end());
        CHECK_EQ(s.size(), held.size());
    }
    held.clear();
    CHECK_EQ(s.size(), std::size_t(0));
}

TEST_MAIN

