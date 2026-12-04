#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Incremental decoder for an HTTP/1.1 chunked message body.
//
// THE FORMAT (CR is 0x0D, LF is 0x0A)
//   body       := chunk* last-chunk trailer* CR LF
//   chunk      := size-line data CR LF        (data is exactly `size` bytes)
//   last-chunk := size-line                   (with size 0)
//   size-line  := hex+ blank* [ ';' ext ] CR LF
//   trailer    := line CR LF                  (line is not empty)
// - hex+ is one or more hex digits, either case, read as a number. Leading
//   zeros are allowed in any amount. A size line that does not start with a
//   hex digit is malformed, an empty one included.
// - blank is a space or a tab. Blanks may follow the digits; after a blank
//   only another blank, ';' or CR may come.
// - ext is any run of bytes other than CR and LF. It is ignored.
// - line is any run of bytes other than CR and LF. The trailer lines are
//   collected, without their CR LF, in trailers().
// - The data bytes of all chunks, in order, form body().
//
// FEEDING
// - feed(data) reads bytes from the front of data and returns how many it
//   consumed. Until the message is complete or broken it consumes everything.
// - The message may be cut into feed calls at ANY byte boundary, including
//   empty pieces. body(), trailers(), done(), error() and the total number of
//   bytes consumed depend only on the bytes, never on where they were cut.
// - The message is complete when the LF of the final CR LF has been consumed.
//   From then on done() is true, and feed consumes nothing and returns 0:
//   bytes after the message belong to whoever comes next.
//
// ERRORS
// - The first byte that cannot continue a valid message is the offending
//   byte. feed returns the number of bytes before it in this call (they
//   count as consumed, and data they carried stays in body()); the offending
//   byte is not consumed. From then on failed() is true, error() says why,
//   and feed consumes nothing and returns 0.
// - BadSize: a byte that does not fit hex+ blank* [ ';' ... ] in a size
//   line, up to its CR.
// - ChunkTooLarge: the hex digit that would make the size greater than
//   limits.max_chunk.
// - BadLineEnd: a byte other than LF directly after a CR that ends a size
//   line, chunk data, a trailer or the body; a byte other than CR directly
//   after chunk data; an LF inside ext or inside a trailer line.
// - BodyTooLarge: the data byte that would make body() longer than
//   limits.max_body.
// - TrailerTooLarge: the trailer byte that would make the total length of
//   all trailer lines (CR LF not counted) greater than
//   limits.max_trailer_bytes.
//
// reset() returns the decoder to its freshly constructed state, keeping the
// limits.
class ChunkDecoder {
public:
    enum class Error { None, BadSize, ChunkTooLarge, BadLineEnd, BodyTooLarge, TrailerTooLarge };

    struct Limits {
        std::uint64_t max_chunk = 1u << 24;
        std::size_t max_body = 1u << 26;
        std::size_t max_trailer_bytes = 1024;
    };

    ChunkDecoder() = default;
    explicit ChunkDecoder(Limits limits) : limits_(limits) {}

    std::size_t feed(std::string_view data);

    bool done() const noexcept { return state_ == State::Done; }
    bool failed() const noexcept { return state_ == State::Failed; }
    Error error() const noexcept { return error_; }
    const std::string& body() const noexcept { return body_; }
    const std::vector<std::string>& trailers() const noexcept { return trailers_; }

    void reset();

private:
    enum class State {
        SizeStart,     // at the first byte of a size line
        Size,          // after at least one hex digit
        SizeBlank,     // after a blank that followed the digits
        Ext,           // inside a chunk extension
        SizeLF,        // after the CR of a size line
        Data,          // inside chunk data
        DataCR,        // after the last data byte of a chunk
        DataLF,        // after the CR that follows chunk data
        TrailerStart,  // at the first byte of a trailer line or of the final CR LF
        Trailer,       // inside a trailer line
        TrailerLF,     // after the CR of a trailer line
        FinalLF,       // after the CR of the final CR LF
        Done,
        Failed,
    };

    void fail(Error e) noexcept;
    void size_line_cr(std::string_view data, std::size_t& i);
    void size_line_done();
    bool trailer_byte(char c);

    Limits limits_;
    State state_ = State::SizeStart;
    Error error_ = Error::None;
    std::uint64_t size_ = 0;       // size being read
    std::uint64_t remaining_ = 0;  // data bytes still expected in this chunk
    std::size_t trailer_bytes_ = 0;
    std::string line_;             // trailer line being read
    std::string body_;
    std::vector<std::string> trailers_;
};

