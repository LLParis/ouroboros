#include <cstddef>
#include <string>
#include <vector>

#include "mathkit.h"

static std::vector<std::string>& notes() {
    static std::vector<std::string> kept;
    return kept;
}

void mk_note(const char* text) { notes().push_back(text); }

std::size_t mk_note_count() { return notes().size(); }

const char* mk_note_at(std::size_t index) { return index < notes().size() ? notes()[index].c_str() : nullptr; }

std::vector<std::string> mk_all_notes() { return notes(); }
