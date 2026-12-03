#include <string>
#include <vector>

#include "mathkit.h"
#include "mini_test.hpp"

TEST(clamp_limits) {
    CHECK_EQ(mk_clamp(5.0, 0.0, 3.0), 3.0);
    CHECK_EQ(mk_clamp(-1.0, 0.0, 3.0), 0.0);
}

TEST(summary_fields) {
    const double values[] = {1.0, 4.0, 2.5, 0.5};
    const mk_summary s = mk_summarize(values, 4);
    CHECK_EQ(s.count, std::size_t(4));
    CHECK_EQ(s.mean, 2.0);
    CHECK_EQ(s.max, 4.0);
}

TEST(scale_multiplies_and_limits) {
    double values[] = {1.0, 2.0, 3.0};
    CHECK_EQ(mk_scale(values, 3, 2.0, 5.0), std::size_t(1));
    CHECK_EQ(values[0], 2.0);
    CHECK_EQ(values[1], 4.0);
    CHECK_EQ(values[2], 5.0);
}

TEST(notes_keep_order) {
    const std::size_t start = mk_note_count();
    mk_note("first");
    mk_note("second");
    CHECK_EQ(mk_note_count(), start + 2);
    CHECK(std::string(mk_note_at(start + 1)) == "second");
    CHECK(mk_note_at(start + 2) == nullptr);
}

TEST(scale_leaves_a_note_from_c) {
    double values[] = {100.0};
    const std::size_t start = mk_note_count();
    mk_scale(values, 1, 1.0, 1.0);
    CHECK_EQ(mk_note_count(), start + 1);
    CHECK(mk_all_notes().back() == "clamped");
}

TEST(vector_overload) { CHECK_EQ(mk_summarize(std::vector<double>{2.0, 4.0}).mean, 3.0); }

TEST_MAIN
