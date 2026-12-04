#include "service.hpp"

#include <utility>
#include <vector>

namespace life {

namespace {

// The live services, oldest first.
std::vector<Service*>& registry() {
    static std::vector<Service*>& list = *new std::vector<Service*>;
    return list;
}

void registry_add(Service* service) { registry().push_back(service); }

void registry_remove(Service* service) {
    std::vector<Service*>& list = registry();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i] == service) {
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

void registry_replace(Service* from, Service* to) {
    for (Service*& entry : registry()) {
        if (entry == from) entry = to;
    }
}

}  // namespace

Service::Service(std::string name, int base_port)
    : name_(std::move(name)),
      base_port_(base_port),
      port_(base_port_ + 1),
      admin_port_(port_ + 100),
      config_(name_ + ".config"),
      socket_(name_ + ".socket"),
      log_(name_ + ".log") {
    registry_add(this);
}

Service::Service(Service&& other) noexcept
    : name_(std::move(other.name_)),
      base_port_(other.base_port_),
      port_(other.port_),
      admin_port_(other.admin_port_),
      config_(std::move(other.config_)),
      socket_(std::move(other.socket_)),
      log_(std::move(other.log_)) {
    other.name_.clear();
    registry_replace(&other, this);
}

Service::~Service() {
    registry_remove(this);
    stop();
}

bool Service::running() const { return config_.is_open() && socket_.is_open() && log_.is_open(); }

bool Service::stop() {
    if (!running()) return false;
    log_.close();
    socket_.close();
    config_.close();
    return true;
}

Service* find_service(const std::string& name) {
    for (Service* service : registry()) {
        if (service->name() == name) return service;
    }
    return nullptr;
}

std::size_t live_services() { return registry().size(); }

}  // namespace life
