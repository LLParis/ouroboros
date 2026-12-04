#include "chunk_decoder.hpp"

#include <algorithm>

#include "chunk_size.hpp"

void ChunkDecoder::reset() {
    Limits keep = limits_;
    *this = ChunkDecoder(keep);
}

void ChunkDecoder::fail(Error e) noexcept {
    state_ = State::Failed;
    error_ = e;
}

// A size line has ended: start the chunk's data, or the trailers after the
// last chunk.
void ChunkDecoder::size_line_done() {
    if (size_ == 0) {
        state_ = State::TrailerStart;
    } else {
        remaining_ = size_;
        state_ = State::Data;
    }
}

// Called on the CR that ends a size line; data[i] is that CR.
void ChunkDecoder::size_line_cr(std::string_view data, std::size_t& i) {
    if (i + 1 < data.size() && data[i + 1] == '\n') {
        ++i;
        size_line_done();
    } else {
        fail(Error::BadLineEnd);
    }
}

// Adds one byte to the trailer line being read; false when it does not fit.
bool ChunkDecoder::trailer_byte(char c) {
    ++trailer_bytes_;
    line_.push_back(c);
    return true;
}

std::size_t ChunkDecoder::feed(std::string_view data) {
    if (state_ == State::Done) return data.size();
    std::size_t n = data.size();
    std::size_t i = 0;
    while (i < n && state_ != State::Done && state_ != State::Failed) {
        char c = data[i];
        switch (state_) {
            case State::SizeStart: {
                int d = hex_digit(c);
                if (c == '\r') {
                    size_ = 0;
                    size_line_cr(data, i);
                    if (state_ == State::Failed) return i;
                    break;
                }
                if (d < 0) {
                    fail(Error::BadSize);
                    return i;
                }
                size_ = 0;
                if (!push_hex_digit(size_, d, limits_.max_chunk)) {
                    fail(Error::ChunkTooLarge);
                    return i;
                }
                state_ = State::Size;
                break;
            }
            case State::Size: {
                int d = hex_digit(c);
                if (d >= 0) {
                    if (!push_hex_digit(size_, d, limits_.max_chunk)) {
                        fail(Error::ChunkTooLarge);
                        return i;
                    }
                } else if (c == ' ' || c == '\t') {
                } else if (c == ';') {
                    state_ = State::Ext;
                } else if (c == '\r') {
                    size_line_cr(data, i);
                    if (state_ == State::Failed) return i;
                } else {
                    fail(Error::BadSize);
                    return i;
                }
                break;
            }
            case State::SizeBlank:
                if (c == ' ' || c == '\t') {
                    // more blanks
                } else if (c == ';') {
                    state_ = State::Ext;
                } else if (c == '\r') {
                    size_line_cr(data, i);
                    if (state_ == State::Failed) return i;
                } else {
                    fail(Error::BadSize);
                    return i;
                }
                break;
            case State::Ext:
                if (c == '\r') {
                    size_line_cr(data, i);
                    if (state_ == State::Failed) return i;
                } else if (c == '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                }
                break;
            case State::SizeLF:
                if (c != '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                }
                size_line_done();
                break;
            case State::Data: {
                std::size_t take = static_cast<std::size_t>(std::min<std::uint64_t>(remaining_, n));
                std::size_t room = limits_.max_body - body_.size();
                if (take > room) {
                    body_.append(data.data() + i, room);
                    fail(Error::BodyTooLarge);
                    return i + room;
                }
                body_.append(data.data() + i, take);
                remaining_ -= take;
                if (remaining_ == 0) state_ = State::DataCR;
                i += take;
                continue;
            }
            case State::DataCR:
                if (c != '\r') {
                    fail(Error::BadLineEnd);
                    return i;
                }
                state_ = State::DataLF;
                break;
            case State::DataLF:
                if (c != '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                }
                state_ = State::SizeStart;
                break;
            case State::TrailerStart:
                if (c == '\r') {
                    state_ = State::Done;
                } else if (c == '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                } else {
                    if (!trailer_byte(c)) {
                        fail(Error::TrailerTooLarge);
                        return i;
                    }
                    state_ = State::Trailer;
                }
                break;
            case State::Trailer:
                if (c == '\r') {
                    state_ = State::TrailerLF;
                } else if (c == '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                } else if (!trailer_byte(c)) {
                    fail(Error::TrailerTooLarge);
                    return i;
                }
                break;
            case State::TrailerLF:
                if (c != '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                }
                trailers_.push_back(line_);
                line_.clear();
                state_ = State::TrailerStart;
                break;
            case State::FinalLF:
                if (c != '\n') {
                    fail(Error::BadLineEnd);
                    return i;
                }
                state_ = State::Done;
                break;
            case State::Done:
            case State::Failed:
                break;
        }
        ++i;
    }
    return i;
}

