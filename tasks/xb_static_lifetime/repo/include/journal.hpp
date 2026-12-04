#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace life {

// A list of text lines, oldest first.
//
// A Journal object stops the program (std::abort) when it is used after its destructor
// has run.
class Journal {
public:
    Journal();
    ~Journal();
    Journal(const Journal&) = delete;
    Journal& operator=(const Journal&) = delete;

    void note(const std::string& line);

    std::size_t size() const;
    const std::vector<std::string>& lines() const;

    // How many lines begin with `prefix`.
    std::size_t count_with_prefix(const std::string& prefix) const;

    // The position of the first line equal to `line`, or size() when there is none.
    std::size_t position_of(const std::string& line) const;

private:
    std::vector<std::string> lines_;
};

// The journal of the program: one object, the same for every translation unit.
//
// It can be used at every moment of the program's life. That includes the time before
// main, while the namespace-scope objects of any translation unit are constructed, and
// the time after main, while objects of static storage duration anywhere in the program
// are destroyed, in whatever order the object files are linked and those objects were
// made. No part of the program ever finds the journal not yet made or already gone, and
// nothing noted in it is ever lost.
Journal& journal();

}  // namespace life
