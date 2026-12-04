#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "cow_string.hpp"
#include "mini_test.hpp"

static const std::size_t kMax = static_cast<std::size_t>(-1);

TEST(copy_assignment_to_itself) {
    {
        CowString a("assigned to itself, sole owner");
        CowString& same = a;
        a = same;
        CHECK(a.view() == "assigned to itself, sole owner");
        CHECK_EQ(a.use_count(), std::size_t(1));
        CowString b(a);
        a = same;
        b = a;
        CHECK_EQ(a.use_count(), std::size_t(2));
        CHECK(b.view() == a.view());
    }
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST(assigning_a_part_of_itself) {
    {
        CowString a("0123456789");
        a = a.substr(2, 5);
        CHECK(a.view() == "23456");
        CHECK_EQ(a.use_count(), std::size_t(1));
        CHECK_EQ(a.capacity(), std::size_t(8));
        a = a.substr(5);
        CHECK_EQ(a.use_count(), std::size_t(0));
        CHECK_EQ(sb_live(), std::size_t(0));
    }
}

TEST(move_assignment_gives_up_the_old_buffer) {
    {
        CowString a("the old text of a"), b("the new text");
        std::size_t live = sb_live();
        a = std::move(b);
        CHECK_EQ(sb_live(), live - 1);
        CHECK(a.view() == "the new text");
        CHECK_EQ(b.use_count(), std::size_t(0));
        CHECK_EQ(b.size(), std::size_t(0));
        CowString keep(a);
        a = CowString();
        CHECK_EQ(keep.use_count(), std::size_t(1));
        CHECK(keep.view() == "the new text");
    }
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST(move_assignment_to_itself) {
    {
        CowString a("moved onto itself");
        CowString& same = a;
        a = std::move(same);
        CHECK(a.view() == "moved onto itself");
        CHECK_EQ(a.use_count(), std::size_t(1));
    }
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST(append_with_spare_room_while_shared) {
    CowString a("abcdef");
    a.reserve(32);
    CowString b(a);
    a.append("XYZ");
    CHECK_EQ(a.use_count(), std::size_t(1));
    CHECK_EQ(b.use_count(), std::size_t(1));
    CHECK_EQ(a.capacity(), std::size_t(12));
    std::size_t before = sb_allocations();
    b.append("123");
    CHECK_EQ(sb_allocations(), before);
    CHECK(a.view() == "abcdefXYZ");
    CHECK(b.view() == "abcdef123");
    CHECK_EQ(b.capacity(), std::size_t(32));
}

TEST(append_after_truncate_while_shared) {
    CowString a("hello world");
    CowString b(a);
    a.truncate(5);
    a.append("!");
    CHECK(a.view() == "hello!");
    CHECK(b.view() == "hello world");
    CHECK_EQ(a.capacity(), std::size_t(10));
    CowString head = b.substr(0, 3);
    CowString tail = b.substr(6);
    head.append("p me");
    CHECK(head.view() == "help me");
    CHECK(b.view() == "hello world");
    CHECK(tail.view() == "world");
    CHECK_EQ(b.use_count(), std::size_t(2));
}

TEST(append_of_own_bytes) {
    CowString a("abcd");
    a.append(a.view());
    CHECK(a.view() == "abcdabcd");
    CHECK_EQ(a.capacity(), std::size_t(8));
    a.append(a.view().substr(2, 4));
    CHECK(a.view() == "abcdabcdcdab");
    CHECK_EQ(a.capacity(), std::size_t(16));
    std::size_t before = sb_allocations();
    a.append(a.view().substr(0, 4));
    CHECK_EQ(sb_allocations(), before);
    CHECK(a.view() == "abcdabcdcdababcd");
    CowString part = a.substr(4, 4);
    std::string_view through_a = a.view().substr(8);
    part.append(through_a);
    CHECK(part.view() == "abcdcdababcd");
    for (int i = 0; i < 6; ++i) a.append(a.view());
    CHECK_EQ(a.size(), std::size_t(1024));
    CHECK(a.view().substr(1008) == "abcdabcdcdababcd");
}

TEST(empty_results_hold_no_buffer) {
    CowString a("some text");
    CowString e1 = a.substr(9);
    CowString e2 = a.substr(3, 0);
    CHECK_EQ(a.use_count(), std::size_t(1));
    CHECK_EQ(e1.use_count(), std::size_t(0));
    CHECK_EQ(e2.capacity(), std::size_t(0));
    CHECK(e2.view().empty());
    bool threw = false;
    try { a.substr(10); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    CowString from_empty("");
    CHECK_EQ(from_empty.use_count(), std::size_t(0));
    std::size_t before = sb_allocations();
    e1.append("");
    e1.reserve(0);
    CHECK_EQ(sb_allocations(), before);
    e1.append("now");
    CHECK(e1.view() == "now");
    CHECK_EQ(e1.capacity(), std::size_t(3));
}

TEST(reserve_rules) {
    CowString a("reserve");
    CowString b(a);
    std::size_t before = sb_allocations();
    b.reserve(3);
    CHECK_EQ(sb_allocations(), before + 1);
    CHECK_EQ(b.capacity(), std::size_t(7));
    CHECK_EQ(a.use_count(), std::size_t(1));
    b.reserve(7);
    a.reserve(0);
    CHECK_EQ(sb_allocations(), before + 1);
    CowString tail = a.substr(2);
    CHECK_EQ(tail.capacity(), std::size_t(5));
    a.clear();
    tail.reserve(5);
    CHECK_EQ(sb_allocations(), before + 1);
    tail.reserve(6);
    CHECK_EQ(sb_allocations(), before + 2);
    CHECK_EQ(tail.capacity(), std::size_t(6));
    CHECK(tail.view() == "serve");
}

TEST(too_large_requests_throw) {
    CowString a("stays as it is");
    const char* where = a.view().data();
    std::size_t before = sb_allocations();
    for (std::size_t n : {kMax, kMax - 1, kMax - 8, sb_max_capacity() + 1}) {
        bool threw = false;
        try { a.reserve(n); } catch (const std::length_error&) { threw = true; }
        CHECK(threw);
        threw = false;
        try { sb_alloc(n); } catch (const std::length_error&) { threw = true; }
        CHECK(threw);
    }
    CHECK_EQ(sb_allocations(), before);
    CHECK(a.view().data() == where);
    CHECK(a.view() == "stays as it is");
    SharedBuf* zero = sb_alloc(0);
    CHECK_EQ(sb_capacity(zero), std::size_t(0));
    sb_release(zero);
    sb_release(nullptr);
    sb_retain(nullptr);
}

TEST(set_char_on_shared_parts) {
    CowString a("0123456789");
    CowString left = a.substr(0, 5), right = a.substr(5);
    a.clear();
    left.set_char(4, 'L');
    right.set_char(0, 'R');
    CHECK(left.view() == "0123L");
    CHECK(right.view() == "R6789");
    CHECK_EQ(left.capacity(), std::size_t(5));
    CHECK_EQ(left.use_count(), std::size_t(1));
    CHECK_EQ(right.use_count(), std::size_t(1));
    CHECK_EQ(right.capacity(), std::size_t(5));
    std::size_t before = sb_allocations();
    right.set_char(1, 'r');
    right.append("");
    CHECK_EQ(sb_allocations(), before);
    CHECK(right.view() == "Rr789");
}

TEST(buffers_are_freed_with_their_last_owner) {
    std::size_t base = sb_live();
    {
        CowString a("first buffer"), b("second buffer");
        CowString a2(a), a3 = a.substr(1, 3);
        CHECK_EQ(sb_live(), base + 2);
        a.clear();
        a2.truncate(0);
        CHECK_EQ(sb_live(), base + 2);
        a3 = b;
        CHECK_EQ(sb_live(), base + 1);
        CHECK_EQ(b.use_count(), std::size_t(2));
        b.set_char(0, 'S');
        CHECK(a3.view() == "second buffer");
        CHECK_EQ(sb_live(), base + 2);
    }
    CHECK_EQ(sb_live(), base);
}

TEST(random_operations_match_strings) {
    std::mt19937 gen(777);
    std::vector<CowString> cow(8);
    std::vector<std::string> ref(8);
    for (int step = 0; step < 6000; ++step) {
        std::size_t i = gen() % 8, j = gen() % 8;
        switch (gen() % 9) {
            case 0: cow[i] = cow[j]; ref[i] = ref[j]; break;
            case 1: {
                std::size_t pos = gen() % (ref[j].size() + 1), len = gen() % 12;
                cow[i] = cow[j].substr(pos, len);
                ref[i] = ref[j].substr(pos, len);
                break;
            }
            case 2: {
                std::string s(gen() % 6, static_cast<char>('a' + step % 26));
                cow[i].append(s);
                ref[i] += s;
                break;
            }
            case 3: {
                std::string s = ref[j];
                if (ref[i].size() + s.size() > 400) break;
                cow[i].append(cow[j].view());
                ref[i] += s;
                break;
            }
            case 4:
                if (!ref[i].empty()) {
                    std::size_t k = gen() % ref[i].size();
                    cow[i].set_char(k, '#');
                    ref[i][k] = '#';
                }
                break;
            case 5: {
                std::size_t n = gen() % 20;
                cow[i].truncate(n);
                if (n < ref[i].size()) ref[i].resize(n);
                break;
            }
            case 6: cow[i].reserve(gen() % 40); break;
            case 7: cow[i] = std::move(cow[j]); if (i != j) { ref[i] = ref[j]; ref[j].clear(); } break;
            default: cow[i].clear(); ref[i].clear(); break;
        }
        for (std::size_t k = 0; k < 8; ++k) {
            CHECK(cow[k].view() == ref[k]);
            if (ref[k].empty() && cow[k].use_count() == 0) CHECK_EQ(cow[k].capacity(), std::size_t(0));
        }
    }
    cow.clear();
    CHECK_EQ(sb_live(), std::size_t(0));
}

TEST_MAIN

