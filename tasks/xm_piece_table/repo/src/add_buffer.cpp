#include "add_buffer.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

AddBuffer::AddBuffer(std::size_t chunk_size) : chunk_size_(chunk_size) {
    if (chunk_size == 0) throw std::invalid_argument("AddBuffer: chunk_size must be positive");
}

AddBuffer::~AddBuffer() {
    for (Chunk& c : chunks_) delete[] c.data;
}

const char* AddBuffer::append(std::string_view text) {
    if (text.empty()) return nullptr;
    if (chunks_.empty()) chunks_.push_back(Chunk{new char[chunk_size_], 0, chunk_size_});
    if (chunks_.back().cap - chunks_.back().used < text.size()) {
        Chunk& full = chunks_.back();
        std::size_t cap = full.cap * 2 + text.size();
        char* bigger = new char[cap];
        std::memcpy(bigger, full.data, full.used);
        delete[] full.data;
        full.data = bigger;
        full.cap = cap;
    }
    Chunk& c = chunks_.back();
    char* dst = c.data + c.used;
    std::memcpy(dst, text.data(), text.size());
    c.used += text.size();
    bytes_ += text.size();
    return dst;
}

