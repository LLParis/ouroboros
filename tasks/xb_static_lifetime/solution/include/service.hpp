#pragma once
#include <cstddef>
#include <string>

#include "resource.hpp"

namespace life {

// A named service that owns three resources: "<name>.config", "<name>.socket" and
// "<name>.log".
//
// Order. The three resources open in that order when the service is made. They close in
// the opposite order (log, socket, config) when the service is stopped or destroyed.
//
// Ports. port() is the base port plus 1, and admin_port() is port() plus 100.
//
// Moving. A Service can be moved into a new object, for example when a std::vector of
// services grows. The new object then is the service: same name, same ports, same open
// resources, nothing written to the journal. The object moved from is no longer a
// service: its name is "", it is not running, and destroying it writes nothing.
class Service {
public:
    Service(std::string name, int base_port);
    ~Service();
    Service(Service&& other) noexcept;

    Service(const Service&) = delete;
    Service& operator=(const Service&) = delete;
    Service& operator=(Service&&) = delete;

    const std::string& name() const { return name_; }
    int port() const { return port_; }
    int admin_port() const { return admin_port_; }

    // Whether the three resources are open.
    bool running() const;

    // Closes the three resources. Returns false, and does nothing, when the service is
    // not running. A stopped service is still live (see find_service).
    bool stop();

private:
    std::string name_;
    int base_port_;
    int port_;
    int admin_port_;
    Resource config_;
    Resource socket_;
    Resource log_;
};

// The live service with that name, or nullptr. A service is live from the moment its
// constructor has finished until its destruction begins. The result is the address of
// the object that is that service now: after a move, the object moved to. When several
// live services have the name, it is the one that became live first.
Service* find_service(const std::string& name);

// How many services are live.
std::size_t live_services();

}  // namespace life
