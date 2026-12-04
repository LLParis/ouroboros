#include "info.hpp"

#include "config.hpp"

namespace tally {

std::string info_line() {
#ifdef TALLY_TRACE
    const char* mode = "trace";
#else
    const char* mode = "plain";
#endif
    return std::string(cfg::app_name) + " " + std::to_string(cfg::version_major) + "." +
           std::to_string(cfg::version_minor) + " mode=" + mode;
}

}  // namespace tally
