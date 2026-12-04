#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "signal.hpp"

using Log = std::vector<int>;

TEST(handlers_run_in_connection_order) {
    Signal s;
    Log log;
    s.connect([&log](int v) { log.push_back(v); });
    s.connect([&log](int v) { log.push_back(v * 10); });
    s.connect([&log](int v) { log.push_back(v * 100); });
    s.emit(1);
    s.emit(2);
    CHECK(log == (Log{1, 10, 100, 2, 20, 200}));
    CHECK_EQ(s.size(), std::size_t(3));
    CHECK(!s.emitting());
}

TEST(disconnect_removes_one_handler) {
    Signal s;
    Log log;
    Signal::Id a = s.connect([&log](int) { log.push_back(1); });
    Signal::Id b = s.connect([&log](int) { log.push_back(2); });
    Signal::Id c = s.connect([&log](int) { log.push_back(3); });
    CHECK(a != b && b != c && a != c);
    CHECK(s.disconnect(b));
    CHECK(!s.disconnect(b));
    s.emit(0);
    CHECK(log == (Log{1, 3}));
    CHECK(s.disconnect(a));
    CHECK(s.disconnect(c));
    CHECK_EQ(s.size(), std::size_t(0));
}

TEST(empty_handlers_are_rejected) {
    Signal s;
    bool threw = false;
    try { s.connect(Signal::Handler()); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CHECK_EQ(s.size(), std::size_t(0));
    s.emit(5);
}

TEST(a_handler_may_disconnect_itself) {
    Signal s;
    Log log;
    Signal::Id self = 0;
    std::string note = "captured text that must stay alive until the handler returns";
    s.connect([&log](int) { log.push_back(1); });
    self = s.connect([&s, &log, &self, note](int) {
        CHECK(s.disconnect(self));
        log.push_back(static_cast<int>(note.size()));
    });
    s.connect([&log](int) { log.push_back(3); });
    s.emit(0);
    CHECK(log == (Log{1, 60, 3}));
    log.clear();
    s.emit(0);
    CHECK(log == (Log{1, 3}));
    CHECK_EQ(s.size(), std::size_t(2));
}

TEST(a_scoped_connection_ends_with_its_scope) {
    Signal s;
    Log log;
    {
        Connection c = s.connect_scoped([&log](int v) { log.push_back(v); });
        CHECK(c.connected());
        s.emit(1);
        CHECK_EQ(s.size(), std::size_t(1));
    }
    s.emit(2);
    CHECK(log == (Log{1}));
    CHECK_EQ(s.size(), std::size_t(0));
}

TEST(a_moved_connection_keeps_the_handler) {
    Signal s;
    Log log;
    Connection outer;
    CHECK(!outer.connected());
    {
        Connection inner = s.connect_scoped([&log](int v) { log.push_back(v); });
        Connection moved(std::move(inner));
        CHECK_EQ(inner.id(), Hub::Id(0));
        outer = std::move(moved);
    }
    s.emit(4);
    CHECK(log == (Log{4}));
    CHECK(outer.connected());
    CHECK(outer.disconnect());
    CHECK(!outer.disconnect());
    s.emit(5);
    CHECK(log == (Log{4}));
}

TEST(a_one_shot_handler_runs_once) {
    Signal s;
    Log log;
    s.connect_once([&log](int v) { log.push_back(v); });
    s.connect([&log](int v) { log.push_back(-v); });
    CHECK_EQ(s.size(), std::size_t(2));
    s.emit(1);
    s.emit(2);
    CHECK(log == (Log{1, -1, -2}));
    CHECK_EQ(s.size(), std::size_t(1));
}

TEST(a_released_connection_leaves_the_handler) {
    Signal s;
    Log log;
    Signal::Id id = 0;
    {
        Connection c = s.connect_scoped([&log](int v) { log.push_back(v); });
        id = c.release();
        CHECK(!c.connected());
    }
    s.emit(7);
    CHECK(log == (Log{7}));
    CHECK(s.disconnect(id));
}

TEST_MAIN

