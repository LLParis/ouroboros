#include "resource.hpp"

#include <utility>

#include "journal.hpp"

namespace life {

Resource::Resource(std::string name) : name_(std::move(name)), open_(true) {
    journal().note("open " + name_);
}

Resource::~Resource() { close(); }

Resource::Resource(Resource&& other) noexcept : name_(std::move(other.name_)), open_(other.open_) {
    other.open_ = false;
    other.name_.clear();
}

Resource& Resource::operator=(Resource&& other) noexcept {
    if (this != &other) {
        close();
        name_ = std::move(other.name_);
        open_ = other.open_;
        other.open_ = false;
        other.name_.clear();
    }
    return *this;
}

bool Resource::close() {
    if (!open_) return false;
    open_ = false;
    journal().note("close " + name_);
    return true;
}

long open_resources(const std::string& prefix) {
    const Journal& all = journal();
    return static_cast<long>(all.count_with_prefix("open " + prefix)) -
           static_cast<long>(all.count_with_prefix("close " + prefix));
}

}  // namespace life
