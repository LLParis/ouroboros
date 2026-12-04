#define LOG_MIN_LEVEL 2

#include "engine.hpp"

#include "log.hpp"

namespace app {

int Engine::step(int load) {
    LOG_DEBUG("step with load " << load);
    if (load < 0)
        LOG_ERROR("negative load " << load);
    else
        ticks_ += load;
    LOG_INFO("ticks " << ticks_);
    if (ticks_ > limit_) LOG_WARN("over limit by " << ticks_ - limit_);
    return ticks_;
}

}  // namespace app
