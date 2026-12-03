#pragma once
#include <string>
#include <string_view>
#include <vector>

// Lexical handling of POSIX style paths. Nothing here looks at a file system.
//
// The normal form of a path:
//  1. A path that starts with '/' is absolute, and its normal form starts with
//     exactly one '/'. Any other path, the empty one included, is relative.
//  2. A run of '/' is one separator. Empty components and "." are dropped.
//  3. ".." removes the component before it when that component is an ordinary
//     name. Directly under the root it is dropped, so "/.." is "/". In a
//     relative path with no ordinary name left to remove it is kept, so "../a"
//     and "../../a" are already normal, and "a/../.." is "..".
//  4. Only "." and ".." are special. "...", ".git" and "..a" are ordinary names.
//  5. The normal form never ends in '/', except that the root is "/".
//  6. A relative path with no components left is ".". So "", ".", "./" and
//     "a/.." all have the normal form ".".
std::string normalize_path(std::string_view path);

// The components of the normal form of path, in order, without separators.
// The root and "." contribute nothing, so "/" and "" both give an empty list.
// Every view points into the characters that `path` refers to, so the result
// stays valid for exactly as long as the caller's own buffer does.
std::vector<std::string_view> path_components(std::string_view path);

// rel resolved against base, in normal form. An absolute rel replaces base. An
// empty base is the current directory, so join_paths("", "a") is "a".
std::string join_paths(std::string_view base, std::string_view rel);

// True when path is dir itself or lies below it. Both must be absolute or both
// relative, otherwise the answer is false. The comparison is by whole
// components of the two normal forms: the components of dir must be the
// leading components of path, and the next component of path, if there is one,
// must not be "..". So "/ab" is not inside "/a", every absolute path is inside
// "/", "a/b" is inside ".", and "../a" is not inside ".".
bool is_inside(std::string_view dir, std::string_view path);

