// tally: reads lines "name<sep>count" from standard input and prints the total of every
// name, one table row per name in ascending order. Empty lines are skipped. A line that
// the Counter refuses ends the program with status 2. `tally --info` prints the info line.
#include <iostream>
#include <string>

#include "format.hpp"
#include "info.hpp"
#include "tally.hpp"

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--info") {
        std::cout << tally::info_line() << '\n';
        return 0;
    }
    tally::Counter counter;
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        if (!counter.add_line(line)) {
            std::cerr << "tally: cannot add: " << line << '\n';
            return 2;
        }
    }
    for (const auto& [name, total] : counter.rows()) std::cout << tally::format_row(name, total) << '\n';
    return 0;
}
