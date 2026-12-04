#include <optional>
#include <utility>
#include <vector>

#include "show.hpp"

namespace other {
struct Version {
    int major;
    int minor;
};
void append(std::string& out, const Version& version) {
    show::append(out, version.major);
    show::append(out, '.');
    show::append(out, version.minor);
}
}  // namespace other

std::string other_unit_line() {
    const std::vector<std::pair<const char*, std::optional<other::Version>>> rows = {
        {"new", other::Version{2, 1}},
        {"old", std::nullopt},
    };
    return show::to_text(rows) + " " + show::join(std::vector<other::Version>{{1, 0}, {1, 5}}, "<");
}
