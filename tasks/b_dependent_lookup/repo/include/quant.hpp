#pragma once
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "labels.hpp"

// Shared operations for a sequence type Self, which derives from SeqOps<Self> and
// provides value_type, size() and get(i).
template <typename Self>
class SeqOps {
public:
    using value_type = typename Self::value_type;

    value_type first() const { return self().get(0); }
    value_type last() const { return self().get(self().size() - 1); }

    // Element i converted to U.
    template <typename U>
    U get_as(std::size_t i) const {
        return static_cast<U>(self().get(i));
    }

    // Every element joined with ", ", each one written by the label() overload for
    // its type.
    std::string describe() const {
        std::string out;
        for (std::size_t i = 0; i < self().size(); ++i) {
            if (i != 0) out += ", ";
            out += label(self().get(i));
        }
        return out;
    }

private:
    const Self& self() const { return static_cast<const Self&>(*this); }
};

// Rounds to the nearest multiple of step. A value halfway between two multiples goes up.
template <typename T>
class Stepper {
public:
    explicit Stepper(T step) : step_(step) {}
    T step() const { return step_; }
    T round(T value) const {
        const double step = static_cast<double>(step_);
        return static_cast<T>(std::floor(static_cast<double>(value) / step + 0.5) * step);
    }

private:
    T step_;
};

// A sequence that stores every pushed value rounded to its step.
template <typename T>
class Quantized : public Stepper<T>, public SeqOps<Quantized<T>> {
public:
    using value_type = T;

    explicit Quantized(T step) : Stepper<T>(step) {}

    void push(T value) { data_.push_back(round(value)); }
    std::size_t size() const { return data_.size(); }
    T get(std::size_t i) const { return data_.at(i); }

    // Every element converted to U.
    template <typename U>
    std::vector<U> all_as() const {
        std::vector<U> out;
        for (std::size_t i = 0; i < size(); ++i) {
            out.push_back(this->get_as<U>(i));
        }
        return out;
    }

private:
    std::vector<T> data_;
};

// Largest element of any sequence with value_type, size() and get(i).
template <typename Seq>
typename Seq::value_type peak(const Seq& seq) {
    Seq::value_type best = seq.get(0);
    for (std::size_t i = 1; i < seq.size(); ++i) {
        if (seq.get(i) > best) best = seq.get(i);
    }
    return best;
}

// Whole numbers have no decimals, as in "15".
std::string label(int value);
