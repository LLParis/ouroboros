#pragma once
#include <string>
#include <vector>

#include "geometry.hpp"
#include "record.hpp"

namespace app {

struct Settings {
    std::string title;
    bool fullscreen = false;
    int volume = 0;
    double gamma = 1.0;
    std::vector<std::string> recent;
    geo::Rect window;
    std::vector<geo::Point> marks;
    friend bool operator==(const Settings&, const Settings&) = default;
};

// The settings as a record with the keys title, fullscreen, volume, gamma, recent,
// window and marks.
wire::Record to_record(const Settings& settings);

// Reads all seven keys. Returns false and leaves `settings` untouched when one is
// missing or does not hold a value of the right type.
bool from_record(const wire::Record& record, Settings& settings);

// to_record(settings).dump(), and its inverse.
std::string save(const Settings& settings);
bool restore(const std::string& text, Settings& settings);

}  // namespace app
