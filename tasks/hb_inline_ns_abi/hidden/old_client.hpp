#pragma once
#include <string>

// A client translation unit that selects v1. Its interface uses no pack
// types, so translation units of either selection can call it.
bool old_record_is_v1();
int old_version();
std::string old_encode(int id, const std::string& name);
std::string old_round_trip(const std::string& text);
std::string old_encode_all_two(int id, const std::string& name);
std::string old_record_as_v2(int id, const std::string& name);
