#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// A named source of one number.
//
// Sensors are handed around and stored as std::unique_ptr<Sensor> and are destroyed
// through that pointer. Destroying a sensor that way destroys the whole object, whatever
// its real class, and releases everything the object holds. The same goes for classes
// that client code derives from Sensor.
class Sensor {
public:
    explicit Sensor(std::string name);
    virtual ~Sensor();

    const std::string& name() const { return name_; }

    // The current value.
    virtual double read() const = 0;

    // A short word for the kind of sensor: "sensor", unless a derived class has a word
    // of its own.
    virtual std::string kind() const;

    // "<name> [<kind>] = <value with one decimal>", as in "boiler [probe] = 71.5".
    std::string describe() const;

private:
    std::string name_;
};

// A value that somebody else keeps up to date.
struct Feed {
    double level = 0.0;
};

// Reads the level of a feed it shares with others. Its kind is "probe".
class Probe : public Sensor {
public:
    Probe(std::string name, std::shared_ptr<const Feed> feed);
    double read() const override;
    std::string kind() const override;

private:
    std::shared_ptr<const Feed> feed_;
};

// Always reads the value it was made with. It has no kind of its own.
class Fixed : public Sensor {
public:
    Fixed(std::string name, double value);
    double read() const override;

private:
    double value_;
};

// Reads another sensor, which it owns, multiplied by a factor. It goes by the name of
// the inner sensor, and its kind is "scaled(<kind of the inner sensor>)".
class Scaled : public Sensor {
public:
    Scaled(std::unique_ptr<Sensor> inner, double factor);
    double read() const override;
    std::string kind() const override;
    const Sensor& inner() const { return *inner_; }

private:
    std::unique_ptr<Sensor> inner_;
    double factor_;
};

// The sum of the sensors added to it, which it owns. An empty total reads 0. Its kind
// is "total".
class Total : public Sensor {
public:
    explicit Total(std::string name);
    void add(std::unique_ptr<Sensor> part);
    std::size_t parts() const { return parts_.size(); }
    double read() const override;
    std::string kind() const override;

private:
    std::vector<std::unique_ptr<Sensor>> parts_;
};
