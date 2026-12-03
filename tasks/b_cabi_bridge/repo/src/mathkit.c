#include <stddef.h>

typedef struct {
    double mean;
    double max;
    size_t count;
} summary;

double mk_clamp(double x, double lo, double hi);
void mk_note(const char* text);

summary mk_summarize(const double* values, size_t n) {
    summary s = {0.0, 0.0, 0};
    if (n == 0) {
        return s;
    }
    double total = 0.0;
    s.max = values[0];
    for (size_t i = 0; i < n; ++i) {
        total += values[i];
        if (values[i] > s.max) {
            s.max = values[i];
        }
    }
    s.mean = total / (double)n;
    s.count = n;
    return s;
}

size_t mk_scale(double* values, size_t n, float factor, float limit) {
    size_t limited = 0;
    for (size_t i = 0; i < n; ++i) {
        const double scaled = values[i] * factor;
        values[i] = mk_clamp(scaled, -limit, limit);
        if (values[i] != scaled) {
            ++limited;
        }
    }
    if (limited > 0) {
        mk_note("clamped");
    }
    return limited;
}
