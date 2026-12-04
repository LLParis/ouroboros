#include "recorder.hpp"

Recorder::Recorder(Bus& bus, const std::string& pattern, int priority) : bus_(bus) { also(pattern, priority); }

void Recorder::also(const std::string& pattern, int priority) {
    handles_.push_back(bus_.subscribe(
        pattern, [this](const Event& event) { lines_.push_back(event.topic + "=" + std::to_string(event.value)); },
        priority));
}

void Recorder::stop() { handles_.clear(); }

std::string Recorder::joined() const {
    std::string out;
    for (const std::string& line : lines_) {
        if (!out.empty()) out += " ";
        out += line;
    }
    return out;
}
