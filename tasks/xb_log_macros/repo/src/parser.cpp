#include "parser.hpp"

#include "log.hpp"

namespace app {

int parse_number(const std::string& text) {
    if (text.empty()) {
        LOG_WARN("empty input");
        return 0;
    }
    int value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            LOG_WARN("bad character '" << c << "' in " << text);
            return 0;
        }
        value = value * 10 + (c - '0');
    }
    LOG_DEBUG("parsed " << text);
    LOG_INFO("number " << value);
    return value;
}

int sum_numbers(const std::vector<std::string>& texts) {
    int total = 0;
    for (const std::string& text : texts) total += parse_number(text);
    LOG_IF(logx::Level::kWarn, total > 1000, "large sum " << total);
    return total;
}

}  // namespace app
