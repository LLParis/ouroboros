#pragma once
#include <string_view>

// Returns true if the whole text matches the whole pattern.
//
//   *       any sequence of characters, including none
//   ?       exactly one character
//   [...]   one character from a class; [!...] is one character not in it
//   \c      the character c itself, so \* matches only '*'; a backslash at the
//           very end of the pattern matches a backslash
//   other   that character itself
//
// Inside a class: a ']' right after '[' or '[!' is a member, not the end. a-z is
// a range, inclusive, by character code; a range whose end is below its start
// matches nothing. A '-' that is first or last in the class is a member. A
// backslash makes the next character a plain member. A '[' with no closing ']'
// is an ordinary character.
//
// With icase, letters match without regard to case: a character matches a class
// member or a range if its lower or its upper case form does.
//
// Time grows at most with pattern length times text length, whatever the pattern.
bool glob_match(std::string_view pattern, std::string_view text, bool icase = false);

