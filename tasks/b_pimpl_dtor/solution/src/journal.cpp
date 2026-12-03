#include "journal.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

struct Journal::Impl {
    std::string title;
    std::vector<std::string> lines;
};

Journal::Journal(std::string title) : impl_(std::make_unique<Impl>()) {
    impl_->title = std::move(title);
}

Journal::~Journal() = default;

Journal::Journal(const Journal& other)
    : impl_(other.impl_ ? std::make_unique<Impl>(*other.impl_) : nullptr) {}

Journal& Journal::operator=(const Journal& other) {
    if (this != &other) {
        impl_ = other.impl_ ? std::make_unique<Impl>(*other.impl_) : nullptr;
    }
    return *this;
}

Journal::Journal(Journal&& other) noexcept = default;

Journal& Journal::operator=(Journal&& other) noexcept = default;

std::string Journal::title() const { return impl_ ? impl_->title : std::string(); }

void Journal::append(std::string line) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    impl_->lines.push_back(std::move(line));
}

std::size_t Journal::line_count() const { return impl_ ? impl_->lines.size() : 0; }

const std::string& Journal::line(std::size_t i) const {
    if (!impl_) throw std::out_of_range("the journal has no lines");
    return impl_->lines.at(i);
}

std::string Journal::text() const {
    std::string out;
    if (!impl_) return out;
    for (const std::string& line : impl_->lines) {
        out += line;
        out += '\n';
    }
    return out;
}
