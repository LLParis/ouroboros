#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace logx {

enum class Level { kDebug = 0, kInfo = 1, kWarn = 2, kError = 3 };

struct Record {
    Level level;
    std::string file;
    int line;
    std::string message;
};

// "DEBUG", "INFO", "WARN" or "ERROR".
inline const char* level_name(Level level);

// The part of `path` after its last '/'; the whole path when it has no '/'.
std::string base_name(const std::string& path);

// The run-time threshold. A record is kept when its level is the threshold or higher.
// The threshold starts at kDebug, so everything is kept. set_threshold returns the
// threshold it replaces.
Level set_threshold(Level level);
Level threshold();

// Whether a record of that level would be kept right now.
bool enabled(Level level);

// Keeps a record when enabled(level). The record's file is base_name(file).
void emit(Level level, const char* file, int line, const std::string& message);

// Every record kept since the program started or clear() was last called, oldest first.
const std::vector<Record>& records();
void clear();

// How many of the kept records have exactly that level.
std::size_t count(Level level);

// The messages of the kept records that came from `file` (a base name), oldest first.
std::vector<std::string> messages_from(const std::string& file);

// "<LEVEL> <file>:<line> <message>", for example "WARN engine.cpp:17 over limit by 3".
inline std::string format(const Record& record) {
    return std::string(level_name(record.level)) + " " + record.file + ":" + std::to_string(record.line) + " " +
           record.message;
}

}  // namespace logx
