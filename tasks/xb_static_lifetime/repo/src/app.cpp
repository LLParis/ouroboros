#include "app.hpp"

namespace {

life::Service the_core("core", 7000);

std::vector<life::Service> the_fleet;

const bool fleet_started = [] {
    for (int i = 0; i < 3; ++i) the_fleet.emplace_back("fleet-" + std::to_string(i), 8000 + 10 * i);
    return true;
}();

std::string line_of(const life::Service& service) {
    return service.name() + ":" + std::to_string(service.port()) + "/" + std::to_string(service.admin_port());
}

}  // namespace

namespace app {

life::Service& core() { return the_core; }

std::vector<life::Service>& fleet() { return the_fleet; }

std::string startup_report() {
    std::string out = line_of(the_core);
    for (const life::Service& service : the_fleet) out += " " + line_of(service);
    return fleet_started ? out : "";
}

}  // namespace app
