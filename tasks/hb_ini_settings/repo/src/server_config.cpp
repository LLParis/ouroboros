#include "server_config.hpp"

ServerConfig load_server(const Settings& settings) {
    ServerConfig config;
    config.host = settings.get_or<std::string>(setting_name("server", "host"), "localhost");
    config.port = settings.get<std::uint16_t>(setting_name("server", "port"));
    config.workers = settings.get_or<int>(setting_name("server", "workers"), 4);
    config.tls = settings.get_or<bool>(setting_name("server", "tls"), false);
    config.timeout = settings.get_or<double>(setting_name("server", "timeout"), 2.5);
    return config;
}

std::vector<Rule> server_rules() {
    return {
        Rule{setting_name("server", "host"), Kind::Text, false},
        Rule{setting_name("server", "port"), Kind::Integer, true, 1, 65535},
        Rule{setting_name("server", "workers"), Kind::Integer, false, 1, 64},
        Rule{setting_name("server", "tls"), Kind::Flag, false},
        Rule{setting_name("server", "timeout"), Kind::Real, false},
    };
}
