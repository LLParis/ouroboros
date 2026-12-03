#pragma once

// Counts the objects of a class. A class opts in by deriving from Counted<itself>:
//
//     struct Parcel : Counted<Parcel> { ... };
//
// Each such class has two counters of its own, shared by the whole program and starting
// at zero. Any class may opt in, classes in client code included.
template <typename T>
class Counted {
public:
    // Objects of T alive right now.
    static int alive() { return alive_; }
    // Objects of T created so far, copies included.
    static int created() { return created_; }

protected:
    Counted() {
        ++alive_;
        ++created_;
    }
    Counted(const Counted&) {
        ++alive_;
        ++created_;
    }
    Counted& operator=(const Counted&) = default;
    ~Counted() { --alive_; }

private:
    static inline int alive_ = 0;
    static inline int created_ = 0;
};
