#include "arena.hpp"

#include <algorithm>
#include <cstdint>
#include <new>
#include <stdexcept>

struct alignas(std::max_align_t) Arena::Chunk {
    Chunk* next;
    std::size_t cap;
    std::size_t used;
};

static char* place(Arena::Chunk* c, std::size_t size, std::size_t align) {
    char* base = reinterpret_cast<char*>(c + 1);
    std::uintptr_t at = reinterpret_cast<std::uintptr_t>(base) + c->used;
    std::size_t pad = static_cast<std::size_t>((align - (at & (align - 1))) & (align - 1));
    if (pad > c->cap - c->used || size > c->cap - c->used - pad) return nullptr;
    char* out = base + c->used + pad;
    c->used += pad + size;
    return out;
}

Arena::Arena(std::size_t chunk_size) : chunk_size_(chunk_size) {}

Arena::~Arena() {
    while (head_ != nullptr) {
        Chunk* next = head_->next;
        ::operator delete(head_);
        head_ = next;
    }
}

void* Arena::alloc(std::size_t size, std::size_t align) {
    if (align == 0 || (align & (align - 1)) != 0) throw std::invalid_argument("align");
    if (size > SIZE_MAX - align - sizeof(Chunk)) throw std::bad_alloc();
    while (current_ != nullptr) {
        if (char* p = place(current_, size, align)) return p;
        if (current_->next == nullptr) break;
        current_ = current_->next;
        current_->used = 0;
    }
    std::size_t cap = std::max(chunk_size_, size + align);
    Chunk* fresh = static_cast<Chunk*>(::operator new(sizeof(Chunk) + cap));
    *fresh = Chunk{nullptr, cap, 0};
    (current_ ? current_->next : head_) = fresh;
    current_ = fresh;
    ++chunks_;
    return place(current_, size, align);
}

void* Arena::alloc_n(std::size_t n, std::size_t elem, std::size_t align) {
    if (n != 0 && elem > SIZE_MAX / n) throw std::bad_alloc();
    return alloc(n * elem, align);
}

Arena::Mark Arena::mark() const { return {current_, current_ ? current_->used : 0}; }

void Arena::rewind(Mark m) {
    if (m.chunk == nullptr) {
        reset();
        return;
    }
    current_ = m.chunk;
    current_->used = m.used;
}

void Arena::reset() {
    current_ = head_;
    if (current_) current_->used = 0;
}

