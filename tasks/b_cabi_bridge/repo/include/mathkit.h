#ifndef MATHKIT_H
#define MATHKIT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mk_summary {
    size_t count;
    double mean;
    double max;
} mk_summary;

/* Limits x to the range lo..hi. */
inline double mk_clamp(double x, double lo, double hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

/* Count, mean and largest of n values. All fields are zero when n is 0. */
mk_summary mk_summarize(const double* values, size_t n);

/* Multiplies each value by factor, then limits it to -limit..limit. Returns how many
   values were limited, and adds the note "clamped" when that number is not zero. */
size_t mk_scale(double* values, size_t n, double factor, double limit);

/* Notes are kept in order for the life of the program. mk_note_at returns NULL past the end. */
void mk_note(const char* text);
size_t mk_note_count(void);
const char* mk_note_at(size_t index);

#ifdef __cplusplus
#include <string>
#include <vector>

// C++ conveniences.
inline mk_summary mk_summarize(const std::vector<double>& values) {
    return mk_summarize(values.data(), values.size());
}
std::vector<std::string> mk_all_notes();
#endif

#ifdef __cplusplus
}
#endif

#endif
