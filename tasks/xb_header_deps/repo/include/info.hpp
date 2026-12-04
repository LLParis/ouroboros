#pragma once
#include <string>

namespace tally {

// "<APP_NAME> <VERSION_MAJOR>.<VERSION_MINOR> mode=<mode>", with the settings of
// config.def; mode is trace when this was compiled with TALLY_TRACE defined, and plain
// otherwise. Example: "tally 2.7 mode=plain".
std::string info_line();

}  // namespace tally
