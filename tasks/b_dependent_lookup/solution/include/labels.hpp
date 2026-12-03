#pragma once
#include <string>

// Floating point values have two decimals, as in "1.25".
std::string label(double value);

// Whole numbers have no decimals, as in "15".
std::string label(int value);
