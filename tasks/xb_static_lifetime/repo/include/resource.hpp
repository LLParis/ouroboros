#pragma once
#include <string>

namespace life {

// Something with a name that is open for a while.
//
// A resource writes "open <name>" to journal() when it opens and "close <name>" when it
// closes. For every resource that was opened the journal gets exactly one of each,
// however often the object that holds it is moved, and whichever object finally closes
// it. An object that holds no resource writes nothing.
class Resource {
public:
    // Holds no resource: not open, name "".
    Resource() = default;

    // Opens a resource with that name.
    explicit Resource(std::string name);

    // Closes the resource if this object still holds an open one.
    ~Resource();

    // Takes over what `other` holds. Afterwards `other` holds no resource: it is not
    // open and its name is "".
    Resource(Resource&& other) noexcept;

    // First closes what this object holds, then takes over what `other` holds as the
    // move constructor does. Assigning an object to itself changes nothing and writes
    // nothing.
    Resource& operator=(Resource&& other) noexcept;

    Resource(const Resource&) = delete;
    Resource& operator=(const Resource&) = delete;

    // Closes the resource now. Returns whether there was an open one. The name stays.
    bool close();

    bool is_open() const { return open_; }
    const std::string& name() const { return name_; }

private:
    std::string name_;
    bool open_ = false;
};

// How many resources whose name begins with `prefix` are open right now, in the whole
// program.
long open_resources(const std::string& prefix = "");

}  // namespace life
