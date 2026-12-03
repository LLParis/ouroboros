#pragma once
#include <string>
#include <vector>

enum class Tier { Guest, Member, Vip, Bulk, Clearance };

// The price after the tier's discount:
//   Guest      full price
//   Member     5% off
//   Vip        10% off, and then the Member discount on top of that
//   Bulk       1.00 off, and nothing else
//   Clearance  half price
double discounted(Tier tier, double price);

// Index of the largest value, the first one if several are equal; -1 for an empty list.
int best_index(const std::vector<int>& values);

// One complete report line, "<name>: <total> units", for any name and any total.
std::string report_line(const std::string& name, long total);
