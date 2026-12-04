#pragma once

// Build settings of the metrics library.
//
//   METRICS_HISTORY       how many of the newest values a series remembers (default 4)
//   METRICS_TRACK_RANGE   1: a series also tracks its smallest and largest value
//                         0: it does not                               (default 1)
//
// Contract:
//
//   * This file is the only place in the project that gives a setting a value. A program
//     that wants other values passes them to every translation unit on the compiler
//     command line (for example -DMETRICS_HISTORY=6 -DMETRICS_TRACK_RANGE=0); a value
//     given that way wins over the default here.
//   * Every translation unit of one program sees the same value of every setting, so
//     every one of them agrees on what a Series is.
//   * Any header of the library compiles as the first or only include of a translation
//     unit, and means the same there as anywhere else.
//   * METRICS_TRACK_RANGE is switched by its value, not by being defined: 0 means off.
//   * METRICS_HISTORY below 1 is a configuration error. With such a value no translation
//     unit that includes a header of the library compiles.
//   * Nothing in the library assumes the default values.

#ifndef METRICS_HISTORY
#define METRICS_HISTORY 4
#endif

#ifndef METRICS_TRACK_RANGE
#define METRICS_TRACK_RANGE 1
#endif

static_assert(METRICS_HISTORY >= 1, "METRICS_HISTORY must be at least 1");
