#pragma once
#include <string>
#include <vector>

namespace app {

// The value of a text of decimal digits. A text that is empty or holds anything else is
// worth a warning and gives 0. A parsed number is worth an INFO record "number <value>".
int parse_number(const std::string& text);

// The sum of the values of all texts.
int sum_numbers(const std::vector<std::string>& texts);

// Checks a list of amounts and returns how many of them are negative. It reports its
// progress with an INFO record "checked <index>" for the 1st, 5th, 9th ... amount it
// has looked at since the program started, and it warns about the first negative amount
// it ever sees, "first negative amount <amount>", and about no later one.
int audit(const std::vector<int>& amounts);

}  // namespace app
