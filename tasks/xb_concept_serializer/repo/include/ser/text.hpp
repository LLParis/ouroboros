#pragma once
#include <string>
#include <string_view>

namespace ser::text {

// The JSON string for the bytes of s, inside double quotes. '"' and '\' are written as
// \" and \\; newline, carriage return and tab as \n, \r and \t; every other byte below
// 0x20 as \u00 followed by two lower-case hex digits (for example \u001f); every other
// byte, including those of 0x80 and above, as it is.
std::string quote(std::string_view s);

// The shortest decimal text that reads back as the same double, in the form that
// std::to_chars gives when it is called with no format and no precision (1.5, 0.1,
// 1e+300, -2). NaN and the infinities have no JSON form and give null.
std::string number(double v);

}  // namespace ser::text
