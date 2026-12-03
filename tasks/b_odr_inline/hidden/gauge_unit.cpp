#include "dial.hpp"

int clamp_in_second(int raw) { return clamp_reading(raw); }

std::string suffixes_in_second() {
    return unit_suffix<int>() + "/" + unit_suffix<double>() + "/" + unit_suffix<char>();
}

int average_in_second(const std::vector<int>& raw) { return average_reading(raw); }
