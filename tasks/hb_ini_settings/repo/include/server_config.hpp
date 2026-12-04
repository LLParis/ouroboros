#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "schema.hpp"
#include "settings.hpp"

// The settings of the section "server".
struct ServerConfig {
    std::string host;      // default "localhost"
    std::uint16_t port;    // required
    int workers;           // default 4
    bool tls;              // default false
    double timeout;        // seconds, default 2.5
};

ServerConfig load_server(const Settings& settings);

// The rules a server section has to satisfy: port 1 to 65535, workers 1 to 64.
std::vector<Rule> server_rules();
