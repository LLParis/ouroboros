#include <stdexcept>
#include <string>

#include "mini_test.hpp"
#include "piece_table.hpp"

TEST(a_new_table_holds_the_original) {
    PieceTable t("the quick brown fox jumps over the lazy dog");
    CHECK(t.text() == "the quick brown fox jumps over the lazy dog");
    CHECK_EQ(t.size(), std::size_t(43));
    CHECK_EQ(t.piece_count(), std::size_t(1));
    PieceTable none;
    CHECK(none.text().empty());
    CHECK_EQ(none.piece_count(), std::size_t(0));
}

TEST(insert_at_both_ends) {
    PieceTable t("the middle of a sentence that is long enough");
    t.insert(0, "Start: ");
    t.insert(t.size(), " :end");
    CHECK(t.text() == "Start: the middle of a sentence that is long enough :end");
    CHECK_EQ(t.piece_count(), std::size_t(3));
}

TEST(insert_inside_a_piece_splits_it) {
    PieceTable t("the quick brown fox jumps over the lazy dog");
    t.insert(10, "very ");
    CHECK(t.text() == "the quick very brown fox jumps over the lazy dog");
    CHECK_EQ(t.piece_count(), std::size_t(3));
    CHECK_EQ(t.size(), std::size_t(48));
    CHECK(t.substr(4, 10) == "quick very");
}

TEST(erase_inside_a_later_piece) {
    PieceTable t("the quick brown fox jumps over the lazy dog");
    t.insert(0, "Look: ");
    t.erase(16, 6);
    CHECK(t.text() == "Look: the quick fox jumps over the lazy dog");
    CHECK_EQ(t.piece_count(), std::size_t(3));
    t.erase(0, 6);
    CHECK(t.text() == "the quick fox jumps over the lazy dog");
    CHECK_EQ(t.piece_count(), std::size_t(2));
}

TEST(typing_extends_one_piece) {
    PieceTable t("[]");
    t.insert(1, "h");
    t.insert(2, "e");
    t.insert(3, "llo");
    CHECK(t.text() == "[hello]");
    CHECK_EQ(t.piece_count(), std::size_t(3));
    t.insert(1, ">");
    CHECK(t.text() == "[>hello]");
    CHECK_EQ(t.piece_count(), std::size_t(4));
}

TEST(a_long_session_keeps_every_byte) {
    PieceTable t("0123456789", 16);
    std::string want = "0123456789";
    for (int i = 0; i < 60; ++i) {
        std::string word = "<w" + std::to_string(i) + ">";
        std::size_t pos = (static_cast<std::size_t>(i) * 7) % (want.size() + 1);
        t.insert(pos, word);
        want.insert(pos, word);
    }
    CHECK(t.text() == want);
    CHECK_EQ(t.size(), want.size());
}

TEST(undo_and_redo_walk_the_history) {
    PieceTable t("abcdef");
    t.insert(3, "XYZ");
    t.erase(0, 2);
    CHECK(t.text() == "cXYZdef");
    CHECK(t.undo());
    CHECK(t.text() == "abcXYZdef");
    CHECK(t.undo());
    CHECK(t.text() == "abcdef");
    CHECK_EQ(t.piece_count(), std::size_t(1));
    CHECK(!t.undo());
    CHECK(t.redo());
    CHECK(t.redo());
    CHECK(t.text() == "cXYZdef");
    CHECK(!t.redo());
}

TEST(positions_past_the_end_throw) {
    PieceTable t("abc");
    bool threw = false;
    try { t.insert(4, "x"); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { t.erase(4, 1); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    t.erase(1, 100);
    CHECK(t.text() == "a");
    CHECK_EQ(t.undo_depth(), std::size_t(1));
}

TEST_MAIN

