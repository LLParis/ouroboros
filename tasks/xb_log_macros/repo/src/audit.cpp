#include "parser.hpp"

#include <cstddef>

#include "log.hpp"

namespace app {

int audit(const std::vector<int>& amounts) {
    int negative = 0;
    for (std::size_t index = 0; index < amounts.size(); ++index) {
        LOG_EVERY(4, logx::Level::kInfo, "checked " << index);
        if (amounts[index] >= 0)
            continue;
        else
            LOG_ONCE(logx::Level::kWarn, "first negative amount " << amounts[index]);
        ++negative;
    }
    return negative;
}

}  // namespace app
