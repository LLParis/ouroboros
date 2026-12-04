#pragma once
#include <cstddef>

// A reference-counted block of bytes. The block and its bookkeeping live in
// one allocation.
//
// - sb_alloc(cap) returns a block with room for cap bytes and a count of 1.
//   cap may be 0. When cap > sb_max_capacity() it throws std::length_error
//   and allocates nothing. sb_max_capacity() is the largest cap for which the
//   size of the whole allocation still fits in std::size_t.
// - sb_retain adds one owner; sb_release removes one, and the block is freed
//   exactly when its last owner releases it. Both accept nullptr and then do
//   nothing.
// - sb_live() is the number of blocks allocated and not yet freed.
//   sb_allocations() is the number of blocks ever allocated. Tests use both.
struct SharedBuf;

SharedBuf* sb_alloc(std::size_t cap);
void sb_retain(SharedBuf* b) noexcept;
void sb_release(SharedBuf* b) noexcept;

char* sb_bytes(SharedBuf* b) noexcept;
std::size_t sb_capacity(const SharedBuf* b) noexcept;
std::size_t sb_refs(const SharedBuf* b) noexcept;

std::size_t sb_max_capacity() noexcept;
std::size_t sb_live() noexcept;
std::size_t sb_allocations() noexcept;

