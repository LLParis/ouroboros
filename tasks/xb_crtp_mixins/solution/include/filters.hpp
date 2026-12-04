#pragma once
#include <cstddef>
#include <string>

#include "filter.hpp"
#include "ring.hpp"

// The filters. Numbers in descriptions are written as printf writes them with "%g".

namespace dsp {

// The sample, limited to the range from low to high.
// Description: "clamp(<low>, <high>)", for example "clamp(0, 10)".
class Clamp : public Filter {
public:
    Clamp(double low, double high);
    std::string describe() const override;

protected:
    double step(double sample) override;

private:
    double low_;
    double high_;
};

// The sample times a factor.
// Description: "scale(<factor>)", for example "scale(2.5)".
class Scale : public Filter {
public:
    explicit Scale(double factor);
    std::string describe() const override;

protected:
    double step(double sample) override;

private:
    double factor_;
};

// The mean of the newest `window` samples fed, or of all of them while fewer have been
// fed. `window` is at least 1.
// Description: "smooth(<window>)", for example "smooth(3)".
class Smooth : public Filter {
public:
    explicit Smooth(std::size_t window);

    using Filter::feed;

    // Feeds the same sample `times` times (at least once) and returns the last output.
    double feed(double sample, int times);

    std::string describe() const override;
    void reset() override;

    // The samples the next output will be computed from, besides the next sample.
    const Ring<double>& window() const { return ring_; }

protected:
    double step(double sample) override;

private:
    Ring<double> ring_;
};

}  // namespace dsp
