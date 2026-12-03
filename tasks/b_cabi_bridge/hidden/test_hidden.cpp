#include <string>
#include <vector>

#include "mathkit.h"
#include "mini_test.hpp"

extern "C" {
double client_clamp(double x);
size_t client_count(const double* values, size_t n);
double client_mean(const double* values, size_t n);
double client_max(const double* values, size_t n);
size_t client_scale(double* values, size_t n);
void client_note(const char* text);
size_t client_note_count(void);
}

TEST(c_client_clamps) {
    CHECK_EQ(client_clamp(5.0), 1.0);
    CHECK_EQ(client_clamp(-5.0), -1.0);
    CHECK_EQ(client_clamp(0.5), 0.5);
}

TEST(c_client_reads_summary) {
    const double values[] = {1.0, 2.0, 6.0};
    CHECK_EQ(client_count(values, 3), std::size_t(3));
    CHECK_EQ(client_mean(values, 3), 3.0);
    CHECK_EQ(client_max(values, 3), 6.0);
}

TEST(cpp_reads_summary) {
    const double values[] = {-3.0, -1.0};
    const mk_summary s = mk_summarize(values, 2);
    CHECK_EQ(s.count, std::size_t(2));
    CHECK_EQ(s.mean, -2.0);
    CHECK_EQ(s.max, -1.0);
}

TEST(empty_summary_is_zero) {
    const mk_summary s = mk_summarize(static_cast<const double*>(nullptr), 0);
    CHECK_EQ(s.count, std::size_t(0));
    CHECK_EQ(s.mean, 0.0);
    CHECK_EQ(s.max, 0.0);
}

TEST(scale_from_both_languages) {
    double a[] = {1.0, 5.0};
    CHECK_EQ(client_scale(a, 2), std::size_t(1));
    CHECK_EQ(a[0], 3.0);
    CHECK_EQ(a[1], 10.0);
    double b[] = {0.1, -8.0};
    CHECK_EQ(mk_scale(b, 2, 0.1, 0.5), std::size_t(1));
    CHECK_NEAR(b[0], 0.01, 1e-12);
    CHECK_EQ(b[1], -0.5);
}

TEST(notes_cross_languages) {
    const std::size_t start = mk_note_count();
    client_note("from c");
    mk_note("from cpp");
    CHECK_EQ(client_note_count(), start + 2);
    CHECK(std::string(mk_note_at(start)) == "from c");
    CHECK(mk_all_notes().back() == "from cpp");
}

TEST(vector_overload_still_there) {
    const mk_summary s = mk_summarize(std::vector<double>{1.0, 3.0, 8.0});
    CHECK_EQ(s.count, std::size_t(3));
    CHECK_EQ(s.max, 8.0);
}

TEST_MAIN
