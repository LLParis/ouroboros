#include "shop.hpp"

std::string report_line(const std::string& name, long total) {
    return name + ": " + std::to_string(total) + " units";
}
