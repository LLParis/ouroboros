#pragma once
#include <vector>

#include "mixins.hpp"

namespace client {

// Client classes that use the mix-ins.
class Tally : public dsp::Counted<Tally> {
public:
    int value = 0;
};

class Other : public dsp::Counted<Other> {};

class Marks : public dsp::Stats<Marks> {
public:
    explicit Marks(std::vector<int> marks) : marks_(std::move(marks)) {}
    std::vector<int> values() const { return marks_; }

private:
    std::vector<int> marks_;
};

// Made in another translation unit.
long tallies_made_elsewhere();
long tallies_live_elsewhere();

}  // namespace client
