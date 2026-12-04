#include "settings.hpp"

#include "text_codec.hpp"
#include "geometry_codec.hpp"

namespace app {

wire::Record to_record(const Settings& settings) {
    wire::Record record;
    record.set_text("title", settings.title);
    record.set_flag("fullscreen", settings.fullscreen);
    record.set("volume", settings.volume);
    record.set("gamma", settings.gamma);
    record.set("recent", settings.recent);
    record.set("window", settings.window);
    record.set("marks", settings.marks);
    return record;
}

bool from_record(const wire::Record& record, Settings& settings) {
    Settings read;
    const bool ok = record.get("title", read.title) && record.get("fullscreen", read.fullscreen) &&
                    record.get("volume", read.volume) && record.get("gamma", read.gamma) &&
                    record.get("recent", read.recent) && record.get("window", read.window) &&
                    record.get("marks", read.marks);
    if (ok) settings = read;
    return ok;
}

std::string save(const Settings& settings) { return to_record(settings).dump(); }

bool restore(const std::string& text, Settings& settings) {
    wire::Record record;
    return record.load(text) && from_record(record, settings);
}

}  // namespace app
