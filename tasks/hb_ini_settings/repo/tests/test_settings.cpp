#include <cstdint>
#include <string>
#include <vector>

#include "ini.hpp"
#include "mini_test.hpp"
#include "schema.hpp"
#include "server_config.hpp"
#include "settings.hpp"

using Lines = std::vector<std::string>;

static const char* const kFile =
    "; site settings\n"
    "name = demo site\n"
    "\n"
    "[server]\n"
    "host = example.org\n"
    "port = 8080\n"
    "tls = yes\n"
    "timeout = 1.5   ; seconds\n"
    "\n"
    "[paths]\n"
    "root = /srv/demo\n"
    "url = http://${server.host}:${server.port}/\n"
    "price = 5 $$\n";

template <typename Fn>
static bool throws_settings_error(Fn fn) {
    try {
        fn();
    } catch (const SettingsError&) {
        return true;
    }
    return false;
}

TEST(sections_and_entries) {
    const Document document = parse_ini(kFile);
    CHECK_EQ(document.sections.size(), std::size_t(3));
    CHECK(document.sections[0].name == "");
    CHECK(document.sections[1].name == "server");
    CHECK_EQ(document.sections[1].entries.size(), std::size_t(4));
    CHECK(document.sections[1].entries[1].key == "port");
    CHECK(document.sections[1].entries[1].value == "8080");
    CHECK_EQ(document.sections[1].entries[1].line, 6);
}

TEST(comments_and_quotes) {
    const Document document = parse_ini("# top\n  ; indented\n[a] ; trailing\nk = v ; note\nq = \"  kept  \"\n");
    CHECK_EQ(document.sections[1].entries.size(), std::size_t(2));
    CHECK(document.sections[1].entries[0].value == "v");
    CHECK(document.sections[1].entries[1].value == "  kept  ");
    CHECK(parse_ini("").sections.size() == 1);
}

TEST(parse_errors_name_the_line) {
    int line = 0;
    try {
        parse_ini("[a]\nk = v\nthis is not an entry\n");
    } catch (const ParseError& error) {
        line = error.line();
    }
    CHECK_EQ(line, 3);
}

TEST(settings_have_names) {
    const Settings settings(parse_ini(kFile));
    CHECK(settings.has("name"));
    CHECK(settings.has("server.host"));
    CHECK(!settings.has("host"));
    CHECK(settings.text("name") == "demo site");
    CHECK(settings.names() == (Lines{"name", "paths.price", "paths.root", "paths.url", "server.host", "server.port",
                                     "server.timeout", "server.tls"}));
    CHECK(setting_name("server", "port") == "server.port");
    CHECK(setting_name("", "name") == "name");
}

TEST(typed_access) {
    const Settings settings(parse_ini(kFile));
    CHECK_EQ(settings.get<long>("server.port"), 8080L);
    CHECK_EQ(settings.get<int>("server.port"), 8080);
    CHECK(settings.get<bool>("server.tls"));
    CHECK_EQ(settings.get<double>("server.timeout"), 1.5);
    CHECK(settings.get<std::string>("paths.root") == "/srv/demo");
    CHECK_EQ(settings.get_or<int>("server.workers", 4), 4);
    CHECK_EQ(settings.get_or<long>("server.port", 1), 8080L);
}

TEST(references_are_expanded) {
    const Settings settings(parse_ini(kFile));
    CHECK(settings.text("paths.url") == "http://example.org:8080/");
    CHECK(settings.get<std::string>("paths.price") == "5 $");
}

TEST(unreadable_values_are_errors) {
    const Settings settings(parse_ini(kFile));
    CHECK(throws_settings_error([&] { settings.get<long>("server.host"); }));
    CHECK(throws_settings_error([&] { settings.get<bool>("server.port"); }));
    CHECK(throws_settings_error([&] { settings.get<double>("name"); }));
    CHECK(throws_settings_error([&] { settings.text("no.such"); }));
}

TEST(server_configuration) {
    const ServerConfig config = load_server(Settings(parse_ini(kFile)));
    CHECK(config.host == "example.org");
    CHECK_EQ(config.port, std::uint16_t(8080));
    CHECK_EQ(config.workers, 4);
    CHECK(config.tls);
    CHECK_EQ(config.timeout, 1.5);
    const ServerConfig plain = load_server(Settings(parse_ini("[server]\nport = 80\n")));
    CHECK(plain.host == "localhost");
    CHECK(!plain.tls);
}

TEST(schema_problems_are_listed) {
    const Settings good(parse_ini("[server]\nport = 443\nworkers = 8\ntls = on\n"));
    CHECK(check(good, server_rules()).empty());
    const Settings bad(parse_ini("[server]\nworkers = 100\ntls = perhaps\ntimeout = soon\n"));
    CHECK(check(bad, server_rules()) == (Lines{"server.port: missing", "server.timeout: not a number",
                                               "server.tls: not a flag", "server.workers: out of range"}));
}

TEST_MAIN
