#define LOG_MIN_LEVEL 0

#include "log.hpp"

int verbose_unit_logs() {
    int evaluated = 0;
    LOG_DEBUG("d" << ++evaluated);
    LOG_INFO("i" << ++evaluated);
    return evaluated;
}
