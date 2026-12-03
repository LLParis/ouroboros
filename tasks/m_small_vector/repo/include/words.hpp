#pragma once
#include <string>

#include "small_vec.hpp"

using Words = SmallVec<std::string, 2>;

// Splits on spaces, skipping empty words.
Words split_words(const std::string& text);
std::string join_words(const Words& words);

