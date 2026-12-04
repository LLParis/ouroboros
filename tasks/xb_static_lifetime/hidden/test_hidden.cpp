#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "app.hpp"
#include "service.hpp"
#include "resource.hpp"
#include "journal.hpp"
#include "mini_test.hpp"

using life::journal;
using life::Resource;
using life::Service;

namespace early_unit {
std::size_t at_start();
std::size_t after_early();
life::Service& service();
}  // namespace early_unit

TEST(journal_works_before_main) {
    CHECK_EQ(early_unit::at_start(), std::size_t(0));
    CHECK_EQ(early_unit::after_early(), std::size_t(3));
    CHECK(journal().lines()[0] == "open early.config");
    CHECK(journal().lines()[2] == "open early.log");
    CHECK(life::find_service("early") == &early_unit::service());
    CHECK_EQ(early_unit::service().port(), 51);
    CHECK_EQ(early_unit::service().admin_port(), 151);
    CHECK(journal().position_of("open core.config") > 2);
}

TEST(moved_from_resource_holds_nothing) {
    const std::size_t mark = journal().size();
    {
        Resource first("h1.file");
        Resource second(std::move(first));
        CHECK(!first.is_open());
        CHECK(first.name().empty());
        CHECK(!first.close());
        CHECK(second.is_open());
        CHECK_EQ(life::open_resources("h1."), 1L);
        Resource third(std::move(second));
        Resource fourth(std::move(third));
        CHECK(fourth.name() == "h1.file");
        CHECK_EQ(journal().size(), mark + 1);
    }
    CHECK_EQ(journal().size(), mark + 2);
    CHECK(journal().lines()[mark + 1] == "close h1.file");
    CHECK_EQ(life::open_resources("h1."), 0L);
}

TEST(objects_without_a_resource_write_nothing) {
    const std::size_t mark = journal().size();
    {
        Resource empty;
        Resource other(std::move(empty));
        Resource target;
        target = std::move(other);
        CHECK(!target.close());
        CHECK(!target.is_open());
    }
    CHECK_EQ(journal().size(), mark);
}

TEST(move_assignment_closes_what_was_held) {
    const std::size_t mark = journal().size();
    Resource held("h2.old");
    Resource incoming("h2.new");
    held = std::move(incoming);
    CHECK_EQ(journal().size(), mark + 3);
    CHECK(journal().lines()[mark + 2] == "close h2.old");
    CHECK(held.name() == "h2.new");
    CHECK(held.is_open());
    CHECK(!incoming.is_open());
    CHECK(incoming.name().empty());
    CHECK_EQ(life::open_resources("h2."), 1L);
    Resource& same = held;
    held = std::move(same);
    CHECK(held.is_open());
    CHECK(held.name() == "h2.new");
    CHECK_EQ(journal().size(), mark + 3);
    held = Resource();
    CHECK_EQ(journal().size(), mark + 4);
    CHECK(journal().lines()[mark + 3] == "close h2.new");
    CHECK(!held.is_open());
}

TEST(growing_vector_of_resources) {
    const std::size_t mark = journal().size();
    {
        std::vector<Resource> files;
        for (int i = 0; i < 40; ++i) files.emplace_back("h3.file" + std::to_string(i));
        CHECK_EQ(journal().size(), mark + 40);
        CHECK_EQ(life::open_resources("h3."), 40L);
        files.erase(files.begin());
        CHECK_EQ(life::open_resources("h3."), 39L);
        CHECK_EQ(journal().count_with_prefix("close h3."), std::size_t(1));
        CHECK(files.front().name() == "h3.file1");
    }
    CHECK_EQ(life::open_resources("h3."), 0L);
    CHECK_EQ(journal().count_with_prefix("close h3."), std::size_t(40));
    CHECK_EQ(journal().count_with_prefix("close h3.file7"), std::size_t(1));
}

TEST(service_closes_in_reverse_order) {
    std::size_t mark = journal().size();
    {
        Service local("h4", 1);
        mark = journal().size();
        CHECK(local.stop());
        CHECK_EQ(journal().size(), mark + 3);
        CHECK(journal().lines()[mark] == "close h4.log");
        CHECK(journal().lines()[mark + 1] == "close h4.socket");
        CHECK(journal().lines()[mark + 2] == "close h4.config");
    }
    CHECK_EQ(journal().size(), mark + 3);
    {
        const Service other("h5", 1);
        mark = journal().size();
    }
    CHECK_EQ(journal().size(), mark + 3);
    CHECK(journal().lines()[mark] == "close h5.log");
    CHECK(journal().lines()[mark + 1] == "close h5.socket");
    CHECK(journal().lines()[mark + 2] == "close h5.config");
}

TEST(moved_service_is_found_at_its_new_address) {
    const std::size_t live_before = life::live_services();
    const std::size_t mark = journal().size();
    {
        std::vector<Service> many;
        for (int i = 0; i < 20; ++i) many.emplace_back("h6-" + std::to_string(i), 100 * i);
        CHECK_EQ(journal().size(), mark + 60);
        CHECK_EQ(life::live_services(), live_before + 20);
        for (int i = 0; i < 20; ++i) {
            CHECK(life::find_service("h6-" + std::to_string(i)) == &many[static_cast<std::size_t>(i)]);
            CHECK(many[static_cast<std::size_t>(i)].running());
            CHECK_EQ(many[static_cast<std::size_t>(i)].port(), 100 * i + 1);
            CHECK_EQ(many[static_cast<std::size_t>(i)].admin_port(), 100 * i + 101);
        }
        CHECK_EQ(life::open_resources("h6-"), 60L);
    }
    CHECK_EQ(life::live_services(), live_before);
    CHECK(life::find_service("h6-3") == nullptr);
    CHECK_EQ(journal().size(), mark + 120);
    CHECK_EQ(life::open_resources("h6-"), 0L);
}

TEST(moved_from_service_is_no_service) {
    const std::size_t live_before = life::live_services();
    Service first("h7", 10);
    const std::size_t mark = journal().size();
    {
        Service second(std::move(first));
        CHECK(first.name().empty());
        CHECK(!first.running());
        CHECK(!first.stop());
        CHECK(second.name() == "h7");
        CHECK(second.running());
        CHECK_EQ(second.port(), 11);
        CHECK(life::find_service("h7") == &second);
        CHECK(life::find_service("") == nullptr);
        CHECK_EQ(life::live_services(), live_before + 1);
        CHECK_EQ(journal().size(), mark);
    }
    CHECK_EQ(journal().size(), mark + 3);
    CHECK(life::find_service("h7") == nullptr);
    CHECK_EQ(life::live_services(), live_before);
}

TEST(fleet_is_live_where_it_is) {
    for (std::size_t i = 0; i < app::fleet().size(); ++i) {
        CHECK(life::find_service("fleet-" + std::to_string(i)) == &app::fleet()[i]);
        CHECK(app::fleet()[i].running());
    }
    CHECK_EQ(life::open_resources("fleet-"), 9L);
    CHECK_EQ(journal().count_with_prefix("close fleet-"), std::size_t(0));
    CHECK_EQ(life::open_resources("core."), 3L);
}

TEST(same_name_finds_the_oldest) {
    Service older("h8", 1);
    Service newer("h8", 2);
    CHECK(life::find_service("h8") == &older);
    {
        Service moved(std::move(older));
        CHECK(life::find_service("h8") == &moved);
    }
    CHECK(life::find_service("h8") == &newer);
    CHECK(newer.stop());
    CHECK(life::find_service("h8") == &newer);
}

TEST_MAIN
