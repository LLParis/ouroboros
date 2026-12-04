#pragma once
#include <stdexcept>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// The file syntax
//
//   I1  A line is empty, a comment (its first character that is not a space
//       or tab is ';' or '#'), a section header "[name]", or an entry
//       "key = value". A header may be followed by a comment.
//   I2  Spaces and tabs around a section name, a key and a value are not part
//       of them.
//   I3  A value may be written in double quotes. It is then the text between
//       the quotes exactly as written, with its spaces and with any ';' and
//       '#'. Only a comment may follow the closing quote.
//   I4  In a value without quotes, a ';' or '#' starts a comment when it is
//       the first thing after the '=' or comes directly after a space or a
//       tab. Anywhere else it belongs to the value: "a;b" and
//       "http://host/#top" are values.
//   I5  Entries before the first header belong to the section named "".
//       That section is always the first of the document, also when it is
//       empty. A header may occur again later in the file; the entries after
//       it join the section of that name, and sections stay in the order in
//       which their names first occurred.
//   I6  ParseError, with the number of the line (counted from 1), for: a line
//       that is none of the forms of I1, an empty section name or key, a
//       quote that is not closed, text other than a comment after a closing
//       quote or after a header, and a key that occurs a second time in its
//       section (reported at the second occurrence).
// ---------------------------------------------------------------------------
struct Entry {
    std::string key;
    std::string value;
    int line;
};

struct Section {
    std::string name;
    std::vector<Entry> entries;
};

struct Document {
    std::vector<Section> sections;
};

class ParseError : public std::runtime_error {
public:
    ParseError(int line, const std::string& what)
        : std::runtime_error("line " + std::to_string(line) + ": " + what), line_(line) {}
    int line() const { return line_; }

private:
    int line_;
};

Document parse_ini(const std::string& text);
