#pragma once
#include <cstddef>
#include <optional>

// Mix-ins. A class gets one by deriving from it with itself as the argument:
//
//     class Tally : public dsp::Counted<Tally> { ... };
//
// They work for any class, in any translation unit, including class templates and
// classes of client code. Any number of translation units may include this header.

namespace dsp {

// Counts the objects of one class.
//
//   live()   how many objects of that class exist right now
//   total()  how many have ever been made
//
// Every way of making an object counts as making one: constructing it afresh, copying
// it and moving it. An object stops being live when it is destroyed, and at no other
// time; assigning to an object makes none and ends none. Each class that derives from
// Counted has counts of its own: Counted<A> and Counted<B> never share a number.
template <class Derived>
class Counted {
public:
    static long live() { return live_; }
    static long total() { return total_; }

protected:
    Counted() { made(); }
    Counted(const Counted&) { made(); }
    Counted(Counted&&) noexcept { made(); }
    Counted& operator=(const Counted&) = default;
    Counted& operator=(Counted&&) = default;
    ~Counted() { --live_; }

private:
    static void made() {
        ++live_;
        ++total_;
    }

    static inline long live_ = 0;
    static inline long total_ = 0;
};

// Summaries of the numbers a class holds. The class provides
//
//     std::vector<T> values() const;      // T is any arithmetic type
//
// and gets:
//
//   mean()  the exact mean of the values as a double (the mean of 1 and 2 is 1.5,
//           whatever T is); 0 when there are no values
//   min()   the smallest value as a double; nothing when there are no values
//   max()   the largest value as a double; nothing when there are no values
template <class Derived>
class Stats {
public:
    double mean() const {
        const auto values = self().values();
        if (values.empty()) return 0.0;
        double sum = 0.0;
        for (const auto& value : values) sum += static_cast<double>(value);
        return sum / static_cast<double>(values.size());
    }

    std::optional<double> min() const {
        const auto values = self().values();
        if (values.empty()) return std::nullopt;
        double best = static_cast<double>(values.front());
        for (const auto& value : values) {
            if (static_cast<double>(value) < best) best = static_cast<double>(value);
        }
        return best;
    }

    std::optional<double> max() const {
        const auto values = self().values();
        if (values.empty()) return std::nullopt;
        double best = static_cast<double>(values.front());
        for (const auto& value : values) {
            if (static_cast<double>(value) > best) best = static_cast<double>(value);
        }
        return best;
    }

private:
    const Derived& self() const { return static_cast<const Derived&>(*this); }
};

}  // namespace dsp
