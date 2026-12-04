#include <string>
#include <utility>
#include <vector>

#include "byte_ring.hpp"
#include "log_reader.hpp"
#include "mini_test.hpp"
#include "record_log.hpp"

static std::string taken(ByteRing& ring, std::size_t n) {
    std::string out(n, '?');
    if (!ring.peek(0, out.data(), n) || !ring.skip(n)) return "<refused>";
    return out;
}

TEST(bytes_come_out_in_the_order_they_went_in) {
    ByteRing ring(16);
    CHECK(ring.write("abcdef", 6));
    CHECK(ring.write("gh", 2));
    CHECK_EQ(ring.size(), std::size_t(8));
    char two[2];
    CHECK(ring.peek(3, two, 2));
    CHECK_EQ(std::string(two, 2), std::string("de"));
    CHECK_EQ(taken(ring, 5), std::string("abcde"));
    CHECK_EQ(taken(ring, 3), std::string("fgh"));
    CHECK_EQ(ring.size(), std::size_t(0));
}

TEST(a_ring_refuses_what_does_not_fit) {
    ByteRing ring(8);
    CHECK(ring.write("12345", 5));
    CHECK(!ring.write("6789", 4));
    CHECK_EQ(ring.size(), std::size_t(5));
    char buf[8];
    CHECK(!ring.peek(2, buf, 4));
    CHECK(!ring.skip(6));
    CHECK(ring.write("678", 3));
    CHECK_EQ(ring.free_space(), std::size_t(0));
    CHECK_EQ(taken(ring, 8), std::string("12345678"));
}

TEST(records_are_stored_and_popped_in_order) {
    RecordLog log(64);
    CHECK(log.append("one"));
    CHECK(log.append("three"));
    CHECK(log.append("eleven chars"));
    CHECK_EQ(log.count(), std::size_t(3));
    CHECK_EQ(log.bytes_used(), std::size_t(8 + 12 + 16));
    std::string out;
    CHECK(log.pop_front(out));
    CHECK_EQ(out, std::string("one"));
    CHECK(log.pop_front(out));
    CHECK_EQ(out, std::string("three"));
    CHECK_EQ(log.count(), std::size_t(1));
    CHECK_EQ(log.dropped(), std::uint64_t(0));
}

TEST(records_are_found_by_sequence_number) {
    RecordLog log(64);
    log.append("first");
    log.append("second");
    log.append("third");
    CHECK_EQ(log.oldest_seq(), std::uint64_t(1));
    CHECK_EQ(log.next_seq(), std::uint64_t(4));
    std::string out;
    CHECK(log.get(2, out));
    CHECK_EQ(out, std::string("second"));
    CHECK(log.get(3, out));
    CHECK_EQ(out, std::string("third"));
    CHECK(!log.get(4, out));
    CHECK(!log.get(0, out));
}

TEST(a_reader_follows_the_log) {
    RecordLog log(64);
    log.append("a");
    LogReader reader(log);
    log.append("bb");
    std::string out;
    CHECK(reader.next(out) == LogReader::Status::Record);
    CHECK_EQ(out, std::string("a"));
    CHECK_EQ(reader.pending(), std::size_t(1));
    CHECK(reader.next(out) == LogReader::Status::Record);
    CHECK_EQ(out, std::string("bb"));
    CHECK(reader.next(out) == LogReader::Status::CaughtUp);
    CHECK_EQ(reader.missed(), std::uint64_t(0));
}

TEST(trimming_and_draining) {
    RecordLog log(128);
    for (int i = 1; i <= 6; ++i) log.append("entry " + std::to_string(i));
    LogReader reader(log);
    std::string out;
    CHECK(log.peek_front(out));
    CHECK_EQ(out, std::string("entry 1"));
    std::vector<std::string> seen;
    CHECK_EQ(reader.drain(seen), std::size_t(6));
    CHECK(seen == log.snapshot());
    CHECK_EQ(log.trim_before(4), std::size_t(3));
    CHECK_EQ(log.dropped(), std::uint64_t(0));
    CHECK(log.snapshot() == (std::vector<std::string>{"entry 4", "entry 5", "entry 6"}));
    CHECK_EQ(reader.missed(), std::uint64_t(0));
    log.clear();
    CHECK_EQ(log.count(), std::size_t(0));
    CHECK_EQ(log.next_seq(), std::uint64_t(7));
    CHECK(!log.peek_front(out));
}

TEST(a_ring_wraps_around_its_end) {
    ByteRing ring(8);
    CHECK(ring.write("abcdef", 6));
    CHECK_EQ(taken(ring, 4), std::string("abcd"));
    CHECK(ring.write("ghijk", 5));
    CHECK_EQ(ring.size(), std::size_t(7));
    CHECK_EQ(taken(ring, 7), std::string("efghijk"));
}

TEST(a_full_log_drops_its_oldest_record) {
    RecordLog log(32);
    CHECK(log.append("alpha"));
    CHECK(log.append("bravo"));
    CHECK(log.append("delta"));
    CHECK_EQ(log.dropped(), std::uint64_t(1));
    CHECK_EQ(log.count(), std::size_t(2));
    CHECK_EQ(log.oldest_seq(), std::uint64_t(2));
    std::string out;
    CHECK(log.pop_front(out));
    CHECK_EQ(out, std::string("bravo"));
    CHECK(log.pop_front(out));
    CHECK_EQ(out, std::string("delta"));
    CHECK(!log.pop_front(out));
}

TEST(a_moved_log_keeps_its_records) {
    RecordLog log(64);
    log.append("kept");
    log.append("also kept");
    RecordLog moved(std::move(log));
    CHECK_EQ(moved.count(), std::size_t(2));
    std::string out;
    CHECK(moved.get(2, out));
    CHECK_EQ(out, std::string("also kept"));
}

TEST_MAIN

