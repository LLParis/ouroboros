#pragma once
#include <string>
#include <vector>

#include "bus.hpp"

// Writes down every event it is served, as "<topic>=<value>".
class Recorder {
public:
    Recorder(Bus& bus, const std::string& pattern, int priority = 0);
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    // Listens to one more pattern.
    void also(const std::string& pattern, int priority = 0);

    // Stops listening. What was written down stays.
    void stop();

    const std::vector<std::string>& lines() const { return lines_; }
    std::string joined() const;

private:
    Bus& bus_;
    std::vector<std::string> lines_;
    std::vector<Subscription> handles_;
};
