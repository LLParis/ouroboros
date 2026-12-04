#include "sink.hpp"

namespace logx {

namespace {

struct State {
    std::vector<Record> records;
    Level threshold = Level::kDebug;
};

State& state() {
    static State& instance = *new State;
    return instance;
}

}  // namespace

const char* level_name(Level level) {
    switch (level) {
        case Level::kDebug:
            return "DEBUG";
        case Level::kInfo:
            return "INFO";
        case Level::kWarn:
            return "WARN";
        case Level::kError:
            return "ERROR";
    }
    return "?";
}

std::string base_name(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

Level set_threshold(Level level) {
    const Level before = state().threshold;
    state().threshold = level;
    return before;
}

Level threshold() { return state().threshold; }

bool enabled(Level level) { return static_cast<int>(level) >= static_cast<int>(state().threshold); }

void emit(Level level, const char* file, int line, const std::string& message) {
    if (!enabled(level)) return;
    state().records.push_back(Record{level, base_name(file), line, message});
}

const std::vector<Record>& records() { return state().records; }

void clear() { state().records.clear(); }

std::size_t count(Level level) {
    std::size_t total = 0;
    for (const Record& record : state().records) {
        if (record.level == level) ++total;
    }
    return total;
}

std::vector<std::string> messages_from(const std::string& file) {
    std::vector<std::string> out;
    for (const Record& record : state().records) {
        if (record.file == file) out.push_back(record.message);
    }
    return out;
}

}  // namespace logx
