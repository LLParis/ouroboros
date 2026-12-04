#pragma once

namespace app {

// Adds up loads. This component keeps only its warnings and errors: its source file sets
// LOG_MIN_LEVEL to 2.
class Engine {
public:
    explicit Engine(int limit) : limit_(limit) {}

    // Adds `load` to the ticks and returns them. A negative load is an error and adds
    // nothing. Ticks above the limit are worth a warning on every step.
    int step(int load);

    int ticks() const { return ticks_; }

private:
    int limit_;
    int ticks_ = 0;
};

}  // namespace app
