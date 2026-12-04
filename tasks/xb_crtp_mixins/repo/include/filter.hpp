#pragma once
#include <string>
#include <vector>

#include "mixins.hpp"

namespace dsp {

// Something that turns a stream of samples into a stream of outputs.
//
// Contract of every filter, whether it is used directly or through a Filter reference
// or pointer:
//
//   * feed(sample) hands one sample to the filter and returns its output for it.
//   * feed(samples) does the same for each sample in order and returns the outputs.
//     Both forms can be called on an object of any filter class.
//   * fed() is the number of samples handed to the filter since it was made or reset.
//   * describe() is the description the filter class documents, also for a const filter
//     and through a base reference; "filter" only when a class documents none.
//   * reset() puts the filter into the state of a newly made filter with the same
//     settings: fed() is 0, and no sample fed before the reset has any influence on an
//     output after it.
//   * Filters are counted as one class: Counted<Filter>.
class Filter : public Counted<Filter> {
public:
    virtual ~Filter() = default;

    double feed(double sample) {
        ++fed_;
        return step(sample);
    }

    std::vector<double> feed(const std::vector<double>& samples) {
        std::vector<double> out;
        for (const double sample : samples) out.push_back(feed(sample));
        return out;
    }

    long fed() const { return fed_; }

    virtual std::string describe() const { return "filter"; }

    virtual void reset() { fed_ = 0; }

protected:
    // The output for one sample.
    virtual double step(double sample) = 0;

private:
    long fed_ = 0;
};

}  // namespace dsp
