#pragma once
#include <cstddef>
#include <string_view>
#include <vector>

// Append-only storage for the text an editor session adds.
//
// - The bytes of an append are stored together, in order, in one chunk; an
//   append is never split across chunks.
// - A chunk has room for chunk_size() bytes. The one exception: text longer
//   than chunk_size() gets a chunk of its own with room for exactly
//   text.size() bytes.
// - An append goes directly after the bytes of the previous append when the
//   newest chunk still has room for all of it. Otherwise a new chunk is
//   started and becomes the newest; room left in older chunks is never used.
// - Stored bytes never move: the pointer append returns stays valid, and the
//   bytes behind it unchanged, until the AddBuffer is destroyed.
// - The text passed to append may be a view of bytes this buffer already
//   stores.
class AddBuffer {
public:
    // Throws std::invalid_argument when chunk_size is 0.
    explicit AddBuffer(std::size_t chunk_size = 4096);
    ~AddBuffer();
    AddBuffer(const AddBuffer&) = delete;
    AddBuffer& operator=(const AddBuffer&) = delete;

    // Stores a copy of text and returns the address of its first byte.
    // Empty text stores nothing, starts no chunk and returns nullptr.
    const char* append(std::string_view text);

    std::size_t chunk_size() const { return chunk_size_; }
    // Chunks started so far.
    std::size_t chunk_count() const { return chunks_.size(); }
    // Bytes stored so far.
    std::size_t bytes() const { return bytes_; }

private:
    struct Chunk {
        char* data;
        std::size_t used;
        std::size_t cap;
    };

    std::size_t chunk_size_;
    std::size_t bytes_ = 0;
    std::vector<Chunk> chunks_;
};

