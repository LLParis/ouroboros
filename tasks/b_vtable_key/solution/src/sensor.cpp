#include "sensor.hpp"

#include <cstdio>
#include <utility>

Sensor::Sensor(std::string name) : name_(std::move(name)) {}

Sensor::~Sensor() = default;

std::string Sensor::kind() const { return "sensor"; }

std::string Sensor::describe() const {
    char value[64];
    std::snprintf(value, sizeof value, "%.1f", read());
    return name_ + " [" + kind() + "] = " + value;
}

Probe::Probe(std::string name, std::shared_ptr<const Feed> feed)
    : Sensor(std::move(name)), feed_(std::move(feed)) {}

double Probe::read() const { return feed_->level; }

std::string Probe::kind() const { return "probe"; }

Fixed::Fixed(std::string name, double value) : Sensor(std::move(name)), value_(value) {}

double Fixed::read() const { return value_; }

Scaled::Scaled(std::unique_ptr<Sensor> inner, double factor)
    : Sensor(inner->name()), inner_(std::move(inner)), factor_(factor) {}

double Scaled::read() const { return inner_->read() * factor_; }

std::string Scaled::kind() const { return "scaled(" + inner_->kind() + ")"; }

Total::Total(std::string name) : Sensor(std::move(name)) {}

void Total::add(std::unique_ptr<Sensor> part) { parts_.push_back(std::move(part)); }

double Total::read() const {
    double sum = 0.0;
    for (const auto& part : parts_) sum += part->read();
    return sum;
}

std::string Total::kind() const { return "total"; }
