#pragma once
#include <cstddef>

// Bump allocator over a chain of chunks. Blocks are never freed one at a time.
class Arena {
public:
    struct Chunk;
    struct Mark {
        Chunk* chunk;
        std::size_t used;
    };

    // chunk_size is the usable size of a normal chunk. A request too big for a
    // normal chunk gets a chunk of its own.
    explicit Arena(std::size_t chunk_size);
    ~Arena();
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    // Returns size usable bytes aligned to align. Live blocks never overlap.
    // A size of zero still returns a non-null aligned pointer.
    // Throws std::invalid_argument unless align is a power of two.
    // Throws std::bad_alloc if size + align + the chunk header overflows size_t.
    void* alloc(std::size_t size, std::size_t align = alignof(std::max_align_t));

    // Storage for n objects of size elem. Throws std::bad_alloc if n * elem
    // overflows size_t, otherwise behaves like alloc.
    void* alloc_n(std::size_t n, std::size_t elem, std::size_t align);

    template <typename T>
    T* alloc_array(std::size_t n) {
        return static_cast<T*>(alloc_n(n, sizeof(T), alignof(T)));
    }

    Mark mark() const;

    // Releases every block allocated after the mark, and keeps all chunks for
    // reuse. Blocks allocated before the mark stay valid. Repeating the requests
    // made after the mark returns the same addresses and adds no chunks.
    void rewind(Mark m);

    // Releases every block and keeps all chunks for reuse. Repeating the requests
    // made since construction returns the same addresses and adds no chunks.
    void reset();

    // How many chunks this arena owns. Only the destructor gives chunks back.
    std::size_t chunk_count() const { return chunks_; }

private:
    std::size_t chunk_size_;
    std::size_t chunks_ = 0;
    Chunk* head_ = nullptr;
    Chunk* current_ = nullptr;
};

