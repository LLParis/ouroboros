#include <cstdint>
#include <deque>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "byte_ring.hpp"
#include "log_reader.hpp"
#include "mini_test.hpp"
#include "record_log.hpp"

using Status = LogReader::Status;

static std::string blob(std::size_t n, unsigned seed) {
    std::string s(n, '\0');
    for (std::size_t i = 0; i < n; ++i) s[i] = static_cast<char>('a' + (seed * 7 + i * 3) % 26);
    return s;
}

static std::size_t frame(std::size_t len) { return 4 + (len + 3) / 4 * 4; }

static std::string contents(const ByteRing& ring) {
    std::string out(ring.size(), '?');
    if (!ring.peek(0, out.data(), out.size())) throw std::runtime_error("peek of everything refused");
    return out;
}

static std::vector<std::string> records(const RecordLog& log) {
    std::vector<std::string> out;
    for (std::uint64_t s = log.oldest_seq(); s < log.next_seq(); ++s) {
        std::string one = "<missing>";
        if (!log.get(s, one)) throw std::runtime_error("record that should be held is not found");
        out.push_back(one);
    }
    return out;
}

template <typename F>
static bool invalid(F&& call) {
    try {
        call();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

TEST(a_ring_matches_a_queue_at_every_wrap_position) {
    std::mt19937 gen(99);
    for (std::size_t cap : {1, 2, 3, 7, 8, 13, 64}) {
        ByteRing ring(cap);
        std::deque<char> model;
        for (int step = 0; step < 600; ++step) {
            const std::string piece = blob(gen() % (cap + 2), static_cast<unsigned>(step));
            if (gen() % 2 == 0) {
                const bool fits = piece.size() <= cap - model.size();
                CHECK_EQ(ring.write(piece.data(), piece.size()), fits);
                if (fits) model.insert(model.end(), piece.begin(), piece.end());
            } else {
                const std::size_t n = gen() % (cap + 2);
                const bool possible = n <= model.size();
                CHECK_EQ(ring.skip(n), possible);
                if (possible) model.erase(model.begin(), model.begin() + static_cast<std::ptrdiff_t>(n));
            }
            CHECK_EQ(ring.size(), model.size());
            CHECK_EQ(contents(ring), std::string(model.begin(), model.end()));
            if (!model.empty()) {
                const std::size_t off = gen() % model.size();
                char one = 0;
                CHECK(ring.peek(off, &one, 1));
                CHECK(one == model[off]);
            }
        }
    }
}

TEST(requests_are_judged_without_wrapping_arithmetic) {
    ByteRing ring(16);
    ring.write("0123456789", 10);
    char buf[16];
    CHECK(!ring.peek(SIZE_MAX, buf, 2));
    CHECK(!ring.peek(SIZE_MAX - 3, buf, 8));
    CHECK(!ring.peek(9, buf, SIZE_MAX));
    CHECK(!ring.peek(11, buf, 0));
    CHECK(ring.peek(10, buf, 0));
    CHECK(ring.peek(10, nullptr, 0));
    CHECK(!ring.peek(10, buf, 1));
    CHECK(!ring.skip(SIZE_MAX));
    CHECK(!ring.write(buf, SIZE_MAX));
    CHECK(ring.write(nullptr, 0));
    CHECK(ring.skip(0));
    CHECK_EQ(contents(ring), std::string("0123456789"));
}

TEST(a_copy_holds_the_same_bytes_in_the_same_order) {
    ByteRing ring(8);
    ring.write("abcdef", 6);
    ring.skip(5);
    ring.write("ghijk", 5);
    ByteRing copy(ring);
    CHECK_EQ(copy.capacity(), std::size_t(8));
    CHECK_EQ(contents(copy), std::string("fghijk"));
    ring.skip(3);
    copy.write("lm", 2);
    CHECK_EQ(contents(copy), std::string("fghijklm"));
    CHECK_EQ(contents(ring), std::string("ijk"));
    ByteRing assigned(3);
    assigned = ring;
    CHECK_EQ(contents(assigned), std::string("ijk"));
    CHECK_EQ(assigned.capacity(), std::size_t(8));
    RecordLog log(32);
    for (unsigned i = 0; i < 9; ++i) log.append(blob(5 + i % 3, i));
    RecordLog twin(log);
    CHECK(records(twin) == records(log));
    CHECK_EQ(twin.oldest_seq(), log.oldest_seq());
    twin.append("only in the twin");
    CHECK(records(twin) != records(log));
}

TEST(a_moved_from_ring_is_an_empty_ring) {
    ByteRing ring(8);
    ring.write("abc", 3);
    ByteRing taken(std::move(ring));
    CHECK_EQ(contents(taken), std::string("abc"));
    CHECK_EQ(ring.capacity(), std::size_t(0));
    CHECK_EQ(ring.size(), std::size_t(0));
    CHECK(!ring.write("x", 1));
    CHECK(ring.write("x", 0));
    CHECK(ring.skip(0));
    char c = 0;
    CHECK(!ring.peek(0, &c, 1));
    CHECK(ring.peek(0, &c, 0));
    ring.clear();
    ring = std::move(taken);
    CHECK_EQ(contents(ring), std::string("abc"));
    CHECK_EQ(taken.capacity(), std::size_t(0));
    RecordLog log(64);
    log.append("moved");
    RecordLog target(8);
    target = std::move(log);
    CHECK(records(target) == (std::vector<std::string>{"moved"}));
    CHECK_EQ(target.capacity(), std::size_t(64));
}

TEST(drops_remove_whole_frames_whatever_the_payload_length) {
    for (std::size_t len = 0; len <= 9; ++len) {
        RecordLog log(48);
        std::deque<std::string> model;
        std::size_t used = 0, dropped = 0;
        for (unsigned i = 0; i < 40; ++i) {
            const std::string payload = blob((len + i % 4) % 11 + (len == 0 ? 0 : 1), i);
            while (used + frame(payload.size()) > 48) {
                used -= frame(model.front().size());
                model.pop_front();
                ++dropped;
            }
            CHECK(log.append(payload));
            model.push_back(payload);
            used += frame(payload.size());
            CHECK_EQ(log.bytes_used(), used);
            CHECK_EQ(log.dropped(), std::uint64_t(dropped));
            CHECK(records(log) == std::vector<std::string>(model.begin(), model.end()));
        }
    }
}

TEST(a_record_larger_than_the_log_is_refused_untouched) {
    RecordLog log(32);
    log.append("stay");
    const std::string big = blob(64, 1);
    CHECK(log.append(big.data(), 28));
    CHECK_EQ(log.count(), std::size_t(1));
    CHECK_EQ(log.dropped(), std::uint64_t(1));
    auto one = std::make_unique<char>('z');
    for (std::size_t len : {std::size_t(29), std::size_t(32), std::size_t(4000), SIZE_MAX - 6, SIZE_MAX - 2, SIZE_MAX}) {
        CHECK(!log.append(one.get(), len));
        CHECK_EQ(log.count(), std::size_t(1));
        CHECK_EQ(log.bytes_used(), std::size_t(32));
        CHECK_EQ(log.next_seq(), std::uint64_t(3));
        CHECK_EQ(log.dropped(), std::uint64_t(1));
    }
    CHECK(records(log) == (std::vector<std::string>{big.substr(0, 28)}));
}

TEST(only_stored_records_get_sequence_numbers) {
    RecordLog log(16);
    CHECK_EQ(log.oldest_seq(), std::uint64_t(1));
    CHECK_EQ(log.next_seq(), std::uint64_t(1));
    CHECK(!log.append(blob(13, 0)));
    CHECK(!log.append(blob(100, 0)));
    CHECK_EQ(log.next_seq(), std::uint64_t(1));
    CHECK(log.append("abc"));
    CHECK(!log.append(blob(20, 0)));
    CHECK(log.append("defgh"));
    CHECK_EQ(log.next_seq(), std::uint64_t(3));
    CHECK_EQ(log.oldest_seq(), std::uint64_t(2));
    std::string out;
    CHECK(log.get(2, out));
    CHECK_EQ(out, std::string("defgh"));
    CHECK(!log.get(1, out));
    CHECK(log.pop_front(out));
    CHECK_EQ(log.oldest_seq(), std::uint64_t(3));
    CHECK_EQ(log.dropped(), std::uint64_t(1));
}

TEST(an_empty_payload_is_a_record) {
    RecordLog log(16);
    CHECK(log.append(""));
    CHECK(log.append(nullptr, 0));
    CHECK_EQ(log.count(), std::size_t(2));
    CHECK_EQ(log.bytes_used(), std::size_t(8));
    CHECK_EQ(log.next_seq(), std::uint64_t(3));
    std::string out = "unchanged";
    CHECK(log.get(2, out));
    CHECK(out.empty());
    for (int i = 0; i < 6; ++i) CHECK(log.append(""));
    CHECK_EQ(log.count(), std::size_t(4));
    CHECK_EQ(log.dropped(), std::uint64_t(4));
    out = "x";
    CHECK(log.pop_front(out));
    CHECK(out.empty());
}

TEST(a_reader_that_falls_behind_is_told_once) {
    RecordLog log(32);
    log.append("r-one");
    LogReader reader(log);
    for (int i = 2; i <= 6; ++i) log.append("r-" + std::to_string(i) + "xx");
    std::string out = "untouched";
    CHECK(reader.next(out) == Status::Lapped);
    CHECK_EQ(out, std::string("untouched"));
    CHECK_EQ(reader.missed(), log.oldest_seq() - 1);
    CHECK_EQ(reader.position(), log.oldest_seq());
    std::vector<std::string> seen;
    while (reader.next(out) == Status::Record) seen.push_back(out);
    CHECK(seen == records(log));
    CHECK(reader.next(out) == Status::CaughtUp);
    const std::uint64_t missed = reader.missed();
    log.append("fresh");
    std::string gone;
    while (log.pop_front(gone)) {
    }
    CHECK(reader.next(out) == Status::Lapped);
    CHECK_EQ(reader.missed(), missed + 1);
    CHECK(reader.next(out) == Status::CaughtUp);
    CHECK_EQ(reader.position(), log.next_seq());
    log.append("after");
    CHECK(reader.next(out) == Status::Record);
    CHECK_EQ(out, std::string("after"));
    CHECK_EQ(reader.missed(), missed + 1);
    for (int i = 0; i < 9; ++i) log.append("burst " + std::to_string(i));
    std::vector<std::string> drained;
    CHECK_EQ(reader.drain(drained), log.count());
    CHECK(drained == log.snapshot());
    CHECK(reader.missed() > missed + 1);
    CHECK_EQ(log.trim_before(log.next_seq() + 5), drained.size());
    CHECK_EQ(log.count(), std::size_t(0));
    CHECK_EQ(log.oldest_seq(), log.next_seq());
}

TEST(readers_are_independent) {
    RecordLog log(64);
    LogReader early(log);
    log.append("one");
    log.append("two");
    LogReader late(log);
    log.append("three");
    std::string out;
    CHECK_EQ(early.pending(), std::size_t(3));
    CHECK(late.next(out) == Status::Record);
    CHECK_EQ(out, std::string("one"));
    log.pop_front(out);
    CHECK_EQ(early.pending(), std::size_t(2));
    CHECK_EQ(late.pending(), std::size_t(2));
    CHECK(early.next(out) == Status::Lapped);
    CHECK_EQ(early.missed(), std::uint64_t(1));
    CHECK(late.next(out) == Status::Record);
    CHECK_EQ(out, std::string("two"));
    CHECK(early.next(out) == Status::Record);
    CHECK_EQ(out, std::string("two"));
    CHECK_EQ(late.missed(), std::uint64_t(0));
}

TEST(constructors_check_their_arguments) {
    CHECK(invalid([] { ByteRing ring(0); }));
    CHECK(invalid([] { RecordLog log(0); }));
    CHECK(invalid([] { RecordLog log(4); }));
    CHECK(invalid([] { RecordLog log(30); }));
    RecordLog smallest(8);
    CHECK(smallest.append("abcd"));
    CHECK(!smallest.append("abcde"));
    CHECK(smallest.append("xy"));
    CHECK(records(smallest) == (std::vector<std::string>{"xy"}));
}

TEST(random_log_traffic_matches_a_model) {
    std::mt19937 gen(31415);
    for (std::size_t cap : {8, 16, 40, 128}) {
        RecordLog log(cap);
        LogReader reader(log);
        std::deque<std::string> model;
        std::uint64_t next = 1, dropped = 0, reader_at = 1, missed = 0;
        std::size_t used = 0;
        for (unsigned step = 0; step < 3000; ++step) {
            unsigned op = gen() % 8;
            if (op < 5) {
                const std::string payload = blob(gen() % (cap / 2 + 6), step);
                const bool fits = payload.size() <= cap - 4;
                if (fits) {
                    while (used + frame(payload.size()) > cap) {
                        used -= frame(model.front().size());
                        model.pop_front();
                        ++dropped;
                    }
                    model.push_back(payload);
                    used += frame(payload.size());
                    ++next;
                }
                CHECK_EQ(log.append(payload), fits);
            } else if (op == 5) {
                std::string out;
                CHECK_EQ(log.pop_front(out), !model.empty());
                if (!model.empty()) {
                    CHECK_EQ(out, model.front());
                    used -= frame(model.front().size());
                    model.pop_front();
                }
            } else {
                std::string out;
                const std::uint64_t oldest = next - model.size();
                Status got = reader.next(out);
                if (reader_at < oldest) {
                    CHECK(got == Status::Lapped);
                    missed += oldest - reader_at;
                    reader_at = oldest;
                } else if (reader_at == next) {
                    CHECK(got == Status::CaughtUp);
                } else {
                    CHECK(got == Status::Record);
                    CHECK_EQ(out, model[reader_at - oldest]);
                    ++reader_at;
                }
                CHECK_EQ(reader.missed(), missed);
            }
            CHECK_EQ(log.count(), model.size());
            CHECK_EQ(log.next_seq(), next);
            CHECK_EQ(log.dropped(), dropped);
            CHECK_EQ(log.bytes_used(), used);
            if (step % 10 == 0) CHECK(records(log) == std::vector<std::string>(model.begin(), model.end()));
        }
    }
}

TEST_MAIN

