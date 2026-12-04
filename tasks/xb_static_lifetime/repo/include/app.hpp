#pragma once
#include <string>
#include <vector>

#include "service.hpp"

namespace app {

// The services the application starts before main: "core" on base port 7000, and the
// fleet "fleet-0", "fleet-1", "fleet-2" on base ports 8000, 8010 and 8020.
life::Service& core();
std::vector<life::Service>& fleet();

// "<name>:<port>/<admin port>" for core and then each fleet member, separated by spaces.
std::string startup_report();

}  // namespace app
