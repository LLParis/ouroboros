#pragma once
#include <cstddef>
#include <memory>
#include <string>

// A titled list of text lines. How the lines are stored is private to src/journal.cpp;
// client code sees only this class.
//
// Copying: the copy has the same title and lines and is independent of the original, so
// changing one never changes the other. Assigning a journal to itself changes nothing.
//
// Moving: the target takes over the title and the lines. The journal that was moved from
// is left empty, with an empty title and no lines, and goes on working like a new one:
// it can be read, appended to, copied and assigned. Moves never throw and are noexcept.
class Journal {
public:
    explicit Journal(std::string title);
    ~Journal();

    Journal(const Journal& other);
    Journal& operator=(const Journal& other);
    Journal(Journal&& other) noexcept;
    Journal& operator=(Journal&& other) noexcept;

    std::string title() const;
    void append(std::string line);
    std::size_t line_count() const;

    // Throws std::out_of_range unless i < line_count().
    const std::string& line(std::size_t i) const;

    // Every line followed by '\n'.
    std::string text() const;

private:
    struct Impl;
    // Null in a journal that was moved from; every member treats null as empty.
    std::unique_ptr<Impl> impl_;
};
