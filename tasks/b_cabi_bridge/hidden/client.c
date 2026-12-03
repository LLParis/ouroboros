#include "mathkit.h"

double client_clamp(double x) { return mk_clamp(x, -1.0, 1.0); }
size_t client_count(const double* values, size_t n) { return mk_summarize(values, n).count; }
double client_mean(const double* values, size_t n) { return mk_summarize(values, n).mean; }
double client_max(const double* values, size_t n) { return mk_summarize(values, n).max; }
size_t client_scale(double* values, size_t n) { return mk_scale(values, n, 3.0, 10.0); }
void client_note(const char* text) { mk_note(text); }
size_t client_note_count(void) { return mk_note_count(); }
