#include "journal.hpp"

#include <cstdio>
#include <cstdlib>

namespace life {

namespace {

// Addresses of journals whose destructor has run.
const Journal* gone[32];
int gone_count = 0;

void must_be_alive(const Journal* journal) {
    for (int i = 0; i < gone_count; ++i) {
        if (gone[i] == journal) {
            std::fputs("journal used after it was destroyed\n", stderr);
            std::abort();
        }
    }
}

}  // namespace

Journal::Journal() {
    for (int i = 0; i < gone_count; ++i) {
        if (gone[i] == this) gone[i] = nullptr;
    }
}

Journal::~Journal() {
    if (gone_count < 32) gone[gone_count++] = this;
}

void Journal::note(const std::string& line) {
    must_be_alive(this);
    lines_.push_back(line);
}

std::size_t Journal::size() const {
    must_be_alive(this);
    return lines_.size();
}

const std::vector<std::string>& Journal::lines() const {
    must_be_alive(this);
    return lines_;
}

std::size_t Journal::count_with_prefix(const std::string& prefix) const {
    must_be_alive(this);
    std::size_t count = 0;
    for (const std::string& line : lines_) {
        if (line.compare(0, prefix.size(), prefix) == 0) ++count;
    }
    return count;
}

std::size_t Journal::position_of(const std::string& line) const {
    must_be_alive(this);
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i] == line) return i;
    }
    return lines_.size();
}

}  // namespace life
