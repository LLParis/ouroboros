#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "add_buffer.hpp"
#include "mini_test.hpp"
#include "piece_table.hpp"

static const std::size_t kMax = static_cast<std::size_t>(-1);

TEST(the_table_owns_its_original) {
    auto src = std::make_unique<std::string>("an original text that is long enough to live on the heap, twice over");
    std::string want = *src;
    PieceTable t(*src);
    src->assign(src->size(), '#');
    src.reset();
    CHECK(t.text() == want);
    t.insert(3, "XX");
    want.insert(3, "XX");
    CHECK(t.text() == want);
    std::string small = "tiny";
    PieceTable s(small);
    small = "ruin";
    CHECK(s.text() == "tiny");
}

TEST(add_buffer_chunk_rules) {
    AddBuffer b(8);
    const char* a = b.append("abcde");
    CHECK_EQ(b.chunk_count(), std::size_t(1));
    const char* c = b.append("fgh");
    CHECK(c == a + 5);
    CHECK_EQ(b.chunk_count(), std::size_t(1));
    const char* d = b.append("i");
    CHECK_EQ(b.chunk_count(), std::size_t(2));
    const char* e = b.append("0123456789ABCDEFGHIJ");
    CHECK_EQ(b.chunk_count(), std::size_t(3));
    const char* f = b.append("z");
    CHECK_EQ(b.chunk_count(), std::size_t(4));
    CHECK(b.append("") == nullptr);
    CHECK_EQ(b.chunk_count(), std::size_t(4));
    CHECK_EQ(b.bytes(), std::size_t(30));
    CHECK(std::string(a, 8) == "abcdefgh");
    CHECK(std::string(d, 1) == "i");
    CHECK(std::string(e, 20) == "0123456789ABCDEFGHIJ");
    CHECK(std::string(f, 1) == "z");
    bool threw = false;
    try { AddBuffer zero(0); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
}

TEST(add_buffer_bytes_never_move) {
    AddBuffer b(32);
    std::vector<const char*> where;
    std::vector<std::string> what;
    for (int i = 0; i < 300; ++i) {
        std::string s(static_cast<std::size_t>(1 + (i * 13) % 50), static_cast<char>('a' + i % 26));
        where.push_back(b.append(s));
        what.push_back(s);
    }
    for (int i = 0; i < 300; ++i) CHECK(std::string(where[i], what[i].size()) == what[i]);
    const char* own = b.append(std::string_view(where[7], what[7].size()));
    CHECK(std::string(own, what[7].size()) == what[7]);
}

TEST(inserts_longer_than_a_chunk) {
    PieceTable t("ab", 4);
    std::string big = "0123456789012345678901234567890123456789";
    t.insert(1, big);
    CHECK(t.text() == "a" + big + "b");
    CHECK_EQ(t.add_buffer().chunk_count(), std::size_t(1));
    t.insert(0, "xyz");
    CHECK_EQ(t.add_buffer().chunk_count(), std::size_t(2));
    CHECK(t.text() == "xyza" + big + "b");
}

TEST(a_run_needs_neighbouring_bytes) {
    PieceTable t("[]", 4);
    t.insert(1, "ab");
    t.insert(3, "cd");
    CHECK_EQ(t.piece_count(), std::size_t(3));
    t.insert(5, "e");  // does not fit in the 4-byte chunk: a new piece
    CHECK_EQ(t.piece_count(), std::size_t(4));
    t.insert(6, "f");
    CHECK_EQ(t.piece_count(), std::size_t(4));
    CHECK(t.text() == "[abcdef]");
    CHECK_EQ(t.add_buffer().chunk_count(), std::size_t(2));
}

TEST(a_run_ends_at_another_position) {
    PieceTable t("0123456789");
    t.insert(5, "ab");
    t.insert(5, "X");  // not where the last insert ended
    CHECK_EQ(t.piece_count(), std::size_t(4));
    CHECK(t.text() == "01234Xab56789");
    t.insert(6, "Y");  // continues the X
    CHECK_EQ(t.piece_count(), std::size_t(4));
    CHECK(t.text() == "01234XYab56789");
    t.insert(7, "");   // changes nothing, keeps the run
    bool threw = false;
    try { t.insert(99, "no"); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    t.erase(3, 0);
    CHECK(!t.redo());
    t.insert(7, "Z");
    CHECK_EQ(t.piece_count(), std::size_t(4));
    CHECK(t.text() == "01234XYZab56789");
    CHECK_EQ(t.undo_depth(), std::size_t(4));
}

TEST(an_erase_ends_the_run) {
    PieceTable t("hello");
    t.insert(0, "AB");
    t.erase(1, 1);
    CHECK(t.text() == "Ahello");
    t.insert(2, "X");
    CHECK(t.text() == "AhXello");
    CHECK_EQ(t.piece_count(), std::size_t(4));
    PieceTable u("hello");
    u.insert(5, "AB");
    u.erase(0, 1);
    u.insert(6, "C");
    CHECK(u.text() == "elloABC");
    CHECK_EQ(u.piece_count(), std::size_t(3));
}

TEST(undo_and_redo_end_the_run) {
    PieceTable t("hello world");
    t.insert(2, "AB");
    CHECK(t.undo());
    t.insert(4, "X");
    CHECK(t.text() == "hellXo world");
    CHECK_EQ(t.piece_count(), std::size_t(3));
    PieceTable u("ab");
    u.insert(2, "c");
    u.insert(3, "d");
    CHECK(u.undo());
    CHECK(u.redo());
    u.insert(4, "e");
    CHECK(u.text() == "abcde");
    CHECK_EQ(u.piece_count(), std::size_t(3));
    CHECK(u.undo());
    CHECK(u.text() == "abcd");
    CHECK_EQ(u.piece_count(), std::size_t(2));
}

TEST(a_new_edit_discards_redo) {
    PieceTable t("abcdef");
    t.insert(6, "1");
    t.insert(0, "2");
    t.erase(1, 2);
    CHECK(t.undo());
    CHECK(t.undo());
    CHECK_EQ(t.redo_depth(), std::size_t(2));
    t.insert(0, "");
    t.erase(2, 0);
    CHECK_EQ(t.redo_depth(), std::size_t(2));
    t.erase(0, 1);
    CHECK_EQ(t.redo_depth(), std::size_t(0));
    CHECK(!t.redo());
    CHECK(t.text() == "bcdef1");
    CHECK_EQ(t.undo_depth(), std::size_t(2));
    CHECK(t.undo());
    CHECK(t.text() == "abcdef1");
    CHECK(t.redo());
    CHECK(t.text() == "bcdef1");
}

TEST(erase_accepts_any_length) {
    PieceTable t("0123456789");
    t.insert(5, "abc");
    t.erase(7, kMax);
    CHECK(t.text() == "01234ab");
    t.erase(1, kMax - 1);
    CHECK(t.text() == "0");
    t.erase(1, kMax);
    CHECK(t.text() == "0");
    CHECK_EQ(t.undo_depth(), std::size_t(3));
    t.erase(0, kMax);
    CHECK_EQ(t.size(), std::size_t(0));
    CHECK_EQ(t.piece_count(), std::size_t(0));
    CHECK(t.substr(0, kMax).empty());
    CHECK(t.undo());
    CHECK(t.undo());
    CHECK(t.substr(3, kMax) == "34ab");
}

TEST(erase_piece_accounting) {
    PieceTable t("aaaa");
    t.insert(4, "bbbb");
    t.insert(0, "cccc");
    t.insert(12, "dddd");  // cccc aaaa bbbb dddd
    CHECK_EQ(t.piece_count(), std::size_t(4));
    t.erase(5, 2);         // strictly inside aaaa
    CHECK_EQ(t.piece_count(), std::size_t(5));
    CHECK(t.text() == "ccccaabbbbdddd");
    t.erase(4, 1);         // exactly the first half of the split piece
    CHECK_EQ(t.piece_count(), std::size_t(4));
    t.erase(2, 8);         // trims cccc, removes two pieces, trims dddd
    CHECK(t.text() == "ccddd");
    CHECK_EQ(t.piece_count(), std::size_t(2));
    t.insert(2, "-");      // exactly between two pieces
    CHECK_EQ(t.piece_count(), std::size_t(3));
    for (int i = 0; i < 4; ++i) CHECK(t.undo());
    CHECK(t.text() == "ccccaaaabbbbdddd");
    CHECK_EQ(t.piece_count(), std::size_t(4));
}

TEST(a_copy_stands_alone) {
    auto src = std::make_unique<PieceTable>("the source table text, long enough to need the heap for sure", 16);
    src->insert(4, "edited ");
    src->erase(0, 4);
    std::string want = src->text();
    PieceTable copy(*src);
    CHECK_EQ(copy.piece_count(), std::size_t(1));
    CHECK_EQ(copy.undo_depth(), std::size_t(0));
    CHECK_EQ(copy.add_buffer().chunk_size(), std::size_t(16));
    CHECK_EQ(copy.add_buffer().bytes(), std::size_t(0));
    src->erase(0, kMax);
    src.reset();
    CHECK(copy.text() == want);
    CHECK(!copy.undo());
    copy.insert(0, ">");
    CHECK(copy.text() == ">" + want);
    PieceTable empty_copy{PieceTable("")};
    CHECK_EQ(empty_copy.piece_count(), std::size_t(0));
}

TEST(random_edits_match_a_string) {
    std::mt19937 gen(4242);
    PieceTable t("seed text for the random walk", 24);
    std::string now = t.text();
    std::vector<std::string> past, future;
    for (int step = 0; step < 3000; ++step) {
        unsigned op = gen() % 10;
        if (op < 5) {
            std::size_t pos = gen() % (now.size() + 1);
            std::string s(gen() % 40, static_cast<char>('a' + step % 26));
            if (!s.empty()) { past.push_back(now); future.clear(); }
            t.insert(pos, s);
            now.insert(pos, s);
        } else if (op < 8) {
            std::size_t pos = gen() % (now.size() + 1);
            std::size_t len = gen() % 30;
            if (std::min(len, now.size() - pos) > 0) { past.push_back(now); future.clear(); }
            t.erase(pos, len);
            now.erase(pos, len);
        } else if (op == 8) {
            bool can = !past.empty();
            CHECK_EQ(t.undo(), can);
            if (can) { future.push_back(now); now = past.back(); past.pop_back(); }
        } else {
            bool can = !future.empty();
            CHECK_EQ(t.redo(), can);
            if (can) { past.push_back(now); now = future.back(); future.pop_back(); }
        }
        CHECK_EQ(t.size(), now.size());
        CHECK_EQ(t.undo_depth(), past.size());
        CHECK_EQ(t.redo_depth(), future.size());
        if (step % 7 == 0) CHECK(t.text() == now);
        std::size_t p = gen() % (now.size() + 1);
        CHECK(t.substr(p, 9) == now.substr(p, 9));
    }
    CHECK(t.text() == now);
}

TEST_MAIN

