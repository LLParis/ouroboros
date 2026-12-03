#include "journal.hpp"

#include <utility>
#include <vector>

struct Journal::Impl {
    std::string title;
    std::vector<std::string> lines;
};

Journal::Journal(std::string title) : impl_(std::make_unique<Impl>()) {
    impl_->title = std::move(title);
}

Journal::Journal(const Journal& other) : impl_(other.impl_) {}

Journal& Journal::operator=(const Journal& other) {
    impl_ = other.impl_;
    return *this;
}

std::string Journal::title() const { return impl_->title; }

void Journal::append(std::string line) { impl_->lines.push_back(std::move(line)); }

std::size_t Journal::line_count() const { return impl_->lines.size(); }

const std::string& Journal::line(std::size_t i) const { return impl_->lines.at(i); }

std::string Journal::text() const {
    std::string out;
    for (const std::string& line : impl_->lines) {
        out += line;
        out += '\n';
    }
    return out;
}
