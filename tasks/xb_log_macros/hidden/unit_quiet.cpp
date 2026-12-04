#define LOG_MIN_LEVEL 3

#include "sink.hpp"
#include "log.hpp"

// Returns how many of the four messages were evaluated.
int quiet_unit_logs() {
    int evaluated = 0;
    LOG_DEBUG("d" << ++evaluated);
    LOG_INFO("i" << ++evaluated);
    LOG_WARN("w" << ++evaluated);
    LOG_ERROR("e" << ++evaluated);
    LOG_IF(logx::Level::kWarn, true, "if-w" << ++evaluated);
    return evaluated;
}
