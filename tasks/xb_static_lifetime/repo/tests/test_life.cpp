#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "mini_test.hpp"
#include "journal.hpp"
#include "resource.hpp"
#include "service.hpp"
#include "app.hpp"

using life::journal;
using life::Resource;
using life::Service;

TEST(startup_is_in_the_journal) {
    const std::size_t config = journal().position_of("open core.config");
    const std::size_t socket = journal().position_of("open core.socket");
    const std::size_t log = journal().position_of("open core.log");
    CHECK(config < socket);
    CHECK(socket < log);
    CHECK(log < journal().size());
    CHECK_EQ(journal().count_with_prefix("open fleet-"), std::size_t(9));
}

TEST(ports_follow_the_base_port) {
    CHECK_EQ(app::core().port(), 7001);
    CHECK_EQ(app::core().admin_port(), 7101);
    const Service local("ports", 100);
    CHECK_EQ(local.port(), 101);
    CHECK_EQ(local.admin_port(), 201);
}

TEST(startup_report_lists_every_service) {
    CHECK(app::startup_report() == "core:7001/7101 fleet-0:8001/8101 fleet-1:8011/8111 fleet-2:8021/8121");
    CHECK_EQ(app::fleet().size(), std::size_t(3));
}

TEST(resource_opens_and_closes) {
    CHECK_EQ(life::open_resources("t1."), 0L);
    {
        const Resource file("t1.file");
        CHECK(file.is_open());
        CHECK(file.name() == "t1.file");
        CHECK_EQ(life::open_resources("t1."), 1L);
        CHECK_EQ(journal().count_with_prefix("open t1.file"), std::size_t(1));
    }
    CHECK_EQ(life::open_resources("t1."), 0L);
    CHECK_EQ(journal().count_with_prefix("close t1.file"), std::size_t(1));
}

TEST(close_happens_once) {
    Resource file("t2.file");
    CHECK(file.close());
    CHECK(!file.close());
    CHECK(!file.is_open());
    CHECK(file.name() == "t2.file");
    CHECK_EQ(journal().count_with_prefix("close t2.file"), std::size_t(1));
}

TEST(resource_moves_to_a_new_object) {
    Resource first("t3.file");
    Resource second(std::move(first));
    CHECK(second.is_open());
    CHECK(second.name() == "t3.file");
    const Resource empty;
    CHECK(!empty.is_open());
    CHECK(empty.name().empty());
}

TEST(services_are_found_by_name) {
    CHECK(life::find_service("core") == &app::core());
    CHECK(life::find_service("nobody") == nullptr);
    const std::size_t before = life::live_services();
    {
        Service local("t4", 1);
        CHECK(life::find_service("t4") == &local);
        CHECK_EQ(life::live_services(), before + 1);
    }
    CHECK(life::find_service("t4") == nullptr);
    CHECK_EQ(life::live_services(), before);
}

TEST(service_runs_until_stopped) {
    Service local("t5", 1);
    CHECK(local.running());
    CHECK_EQ(life::open_resources("t5."), 3L);
    CHECK(local.stop());
    CHECK(!local.stop());
    CHECK(!local.running());
    CHECK_EQ(life::open_resources("t5."), 0L);
    CHECK(life::find_service("t5") == &local);
}

TEST(service_opens_in_order) {
    const std::size_t mark = journal().size();
    const Service local("t6", 1);
    CHECK_EQ(journal().size(), mark + 3);
    CHECK(journal().lines()[mark] == "open t6.config");
    CHECK(journal().lines()[mark + 1] == "open t6.socket");
    CHECK(journal().lines()[mark + 2] == "open t6.log");
}

TEST_MAIN
