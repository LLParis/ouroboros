#pragma once
#include <sstream>

#include "log_config.hpp"
#include "sink.hpp"

// Logging statements.
//
//     LOG_DEBUG(message);  LOG_INFO(message);  LOG_WARN(message);  LOG_ERROR(message);
//     LOG_IF(level, condition, message);
//     LOG_ONCE(level, message);
//     LOG_EVERY(n, level, message);
//
// `message` is what would follow `stream <<`: LOG_INFO("x=" << x << ", y=" << y).
// `level` is an expression of type logx::Level and `condition` one that converts to bool.
//
// A statement that is kept by the translation unit (log_config.hpp) and whose level is
// enabled at run time (sink.hpp) hands one record to logx::emit, with the file and the
// line of the statement.
//
// LOG_ONCE and LOG_EVERY count how often control reaches them, whether or not a record
// is then kept. LOG_ONCE behaves like the plain statement of that level the first time it
// is reached and does nothing after that. LOG_EVERY behaves like the plain statement the
// 1st, the (n+1)th, the (2n+1)th ... time it is reached and does nothing the other
// times; n is at least 1. Every such statement in the program text counts for itself:
// two statements never share a count, wherever they stand.
//
// What every statement guarantees:
//
//   * Together with its semicolon it is exactly one statement, wherever a statement may
//     stand: as the body of an if, else, for or while without braces, and between an if
//     and its else. An else that follows it belongs to the if the reader sees in front
//     of it.
//   * The message is evaluated once when a record is made, and not at all otherwise: not
//     when the level is below LOG_MIN_LEVEL, not when the level is not enabled at run
//     time, and for LOG_IF not when the condition is false.
//   * The level and the condition of LOG_IF are evaluated exactly once each. The
//     condition is evaluated whether or not the level is enabled.
//   * The message may be any such expression: it may contain commas that are not inside
//     parentheses, as in std::pair<int, int>(1, 2).first.
//   * The statement means the same whatever names the surrounding code uses for its own
//     variables. Only names that begin with logx_ or LOGX_ are reserved for this header.

#define LOGX_STATEMENT(logx_level_arg, ...)                                                    \
    {                                                                                          \
        const ::logx::Level logx_level_ = (logx_level_arg);                                    \
        if (static_cast<int>(logx_level_) >= LOG_MIN_LEVEL) {                                 \
            ::std::ostringstream os;                                                           \
            os << __VA_ARGS__;                                                                 \
            ::logx::emit(logx_level_, __FILE__, __LINE__, os.str());                           \
        }                                                                                      \
    }

#define LOG_DEBUG(message) LOGX_STATEMENT(::logx::Level::kDebug, message)
#define LOG_INFO(message) LOGX_STATEMENT(::logx::Level::kInfo, message)
#define LOG_WARN(message) LOGX_STATEMENT(::logx::Level::kWarn, message)
#define LOG_ERROR(message) LOGX_STATEMENT(::logx::Level::kError, message)

#define LOG_IF(logx_level_arg, logx_condition_arg, ...) \
    if (logx_condition_arg) LOGX_STATEMENT(logx_level_arg, __VA_ARGS__)
namespace logx {
inline long& logx_reached() {
    static long count = 0;
    return count;
}
}  // namespace logx

#define LOG_ONCE(logx_level_arg, ...)                         \
    do {                                                      \
        static bool logx_done_ = false;                       \
        if (!logx_done_) {                                    \
            logx_done_ = true;                                \
            LOGX_STATEMENT(logx_level_arg, __VA_ARGS__);      \
        }                                                     \
    } while (false)

#define LOG_EVERY(logx_n_arg, logx_level_arg, ...)                                            \
    do {                                                                                      \
        if (::logx::logx_reached()++ % (logx_n_arg) == 0) LOGX_STATEMENT(logx_level_arg, __VA_ARGS__); \
    } while (false)
