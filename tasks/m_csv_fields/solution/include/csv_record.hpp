#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// One line of comma separated values, split into its fields.
//
// A well formed line:
//  - Fields are separated by commas. A line with n separating commas has n + 1
//    fields, so "a,b," has three fields, the last one empty, and the empty
//    line has exactly one field, which is empty.
//  - A field is quoted when its first character is '"'. A quoted field runs to
//    the next '"' that is not doubled. Inside it commas, carriage returns and
//    line feeds are ordinary data, and "" stands for one '"' character.
//  - Right after the closing quote there must be a comma or the end of the
//    line. Anything else is malformed, and so is a quoted field that never
//    closes.
//  - In a field that is not quoted, '"' is malformed wherever it stands, and
//    so are carriage return and line feed.
//  - Nothing is trimmed. Spaces are data, and a space in front of a quote
//    makes the field an unquoted one.
//  - One line ending at the very end, "\n" or "\r\n", is not part of the line.
//    It is removed first, before anything else is looked at.
//
// A malformed line gives ok() == false and size() == 0.
//
// The record keeps its own copy of the field text. A view returned by field()
// stays valid for as long as the CsvRecord it came from is alive and is not
// assigned to, whatever happens to the line it was parsed from. Copies are
// complete and independent: a copy, or a record that was moved into, keeps
// working after the original is destroyed.
class CsvRecord {
public:
    explicit CsvRecord(std::string_view line);

    bool ok() const { return ok_; }
    std::size_t size() const { return spans_.size(); }
    // Field i with its quotes removed and doubled quotes folded. Throws
    // std::out_of_range unless i < size().
    std::string_view field(std::size_t i) const;
    // All fields as separate strings.
    std::vector<std::string> to_strings() const;

private:
    // Records the field that starts at offset begin of text_ and runs to its end.
    void finish_field(std::size_t begin);

    std::string text_;                                       // the decoded fields, one after another
    std::vector<std::pair<std::size_t, std::size_t>> spans_;  // offset and length of each field in text_
    bool ok_ = false;
};

