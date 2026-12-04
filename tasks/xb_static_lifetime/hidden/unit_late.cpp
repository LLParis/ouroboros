// This file is first on the link line: `last_out` is made before anything else in the
// program and destroyed after everything else.
#include <cstddef>
#include <cstdio>
#include <string>

#include "journal.hpp"
#include "resource.hpp"

namespace {

struct LastOut {
    ~LastOut() {
        life::Journal& all = life::journal();
        bool usable = true;
        {
            const std::size_t mark = all.size();
            life::Resource late("late.file");
            usable = usable && life::open_resources("late.") == 1;
            usable = usable && all.size() == mark + 1 && all.lines().back() == "open late.file";
        }
        usable = usable && life::open_resources("late.") == 0 && all.lines().back() == "close late.file";
        usable = usable && all.position_of("open core.config") < all.size();
        if (usable) {
            std::printf("PASS journal_outlives_every_static_object\n");
        } else {
            std::printf("FAIL journal_outlives_every_static_object: wrong content\n");
        }

        const std::size_t log = all.position_of("close core.log");
        const std::size_t socket = all.position_of("close core.socket");
        const std::size_t config = all.position_of("close core.config");
        const bool ordered = log < socket && socket < config && config < all.size();
        const bool once = all.count_with_prefix("close core.") == 3 && all.count_with_prefix("close fleet-") == 9 &&
                          all.count_with_prefix("close early.") == 3 && life::open_resources("") == 0;
        if (ordered && once) {
            std::printf("PASS static_services_close_once_in_reverse_at_exit\n");
        } else {
            std::printf("FAIL static_services_close_once_in_reverse_at_exit: ordered=%d once=%d\n", ordered, once);
        }
        std::fflush(stdout);
    }
};

LastOut last_out;

}  // namespace
