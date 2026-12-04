#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "add_buffer.hpp"

// The text of an editor buffer, kept as a sequence of pieces. A piece is a
// run of bytes that sit next to each other in memory, either in the table's
// own copy of the original text or in its AddBuffer. The text is the pieces
// read in order.
//
// OWNERSHIP
// - The table keeps its own copy of the original text. The caller's string
//   may be changed or destroyed right after the constructor returns.
// - Text passed to insert is copied into the AddBuffer (one append per
//   insert that changes something; nothing is appended otherwise).
//
// PIECES (piece_count() is part of the contract)
// - No piece is empty. A table with empty text has no pieces; a new table
//   with non-empty original text has exactly one.
// - insert at the start or end of the text, or exactly between two pieces,
//   adds one piece. insert strictly inside a piece adds two (that piece is
//   split around the new one).
// - Typing run: an insert adds no piece, and instead lengthens the piece that
//   ends at pos, when both of these hold: (1) the last call that changed the
//   table was an insert whose text ended exactly at pos, and (2) the AddBuffer
//   stored the new bytes directly after the bytes of that insert. Calls that
//   throw or change nothing are ignored for (1); an erase, undo or redo that
//   changes the table ends the run.
// - erase removes every piece that lies completely inside the erased range
//   and trims the pieces it only partly covers. An erase strictly inside one
//   piece therefore adds one piece. Pieces are never merged by erase.
// - undo and redo bring back exactly the pieces of the state they return to.
//
// HISTORY
// - Every insert or erase that changes the table can be undone, one call at
//   a time, newest first. insert of empty text and erase of nothing change
//   nothing and leave the history alone.
// - redo re-applies the most recently undone change. A new insert or erase
//   that changes the table discards everything that could be redone.
class PieceTable {
public:
    explicit PieceTable(std::string_view original = {}, std::size_t chunk_size = 4096);

    // A copy has the same text and chunk size, does not depend on the source
    // in any way (the source may be edited or destroyed), has exactly one
    // piece (none when the text is empty), a fresh AddBuffer and an empty
    // history.
    PieceTable(const PieceTable& o);
    PieceTable& operator=(const PieceTable&) = delete;

    std::size_t size() const { return size_; }
    std::string text() const;
    // The bytes [pos, pos + len), with len cut off at the end of the text.
    // Throws std::out_of_range when pos > size().
    std::string substr(std::size_t pos, std::size_t len) const;

    // Inserts text before position pos. Throws std::out_of_range when
    // pos > size(); nothing changes then and nothing is appended.
    void insert(std::size_t pos, std::string_view text);
    // Removes the bytes [pos, pos + len), with len cut off at the end of the
    // text; any len is allowed, including the largest std::size_t. Throws
    // std::out_of_range when pos > size().
    void erase(std::size_t pos, std::size_t len);

    // Returns false, and changes nothing, when there is nothing to undo/redo.
    bool undo();
    bool redo();

    std::size_t piece_count() const { return pieces_.size(); }
    std::size_t undo_depth() const { return undo_.size(); }
    std::size_t redo_depth() const { return redo_.size(); }
    const AddBuffer& add_buffer() const { return add_; }

private:
    struct Piece {
        const char* ptr;
        std::size_t len;
    };
    struct Snapshot {
        std::vector<Piece> pieces;
        std::size_t size;
    };
    struct Spot {
        std::size_t index;   // piece that holds the position, or piece_count()
        std::size_t offset;  // bytes into that piece
    };

    Spot locate(std::size_t pos) const;
    void remember();

    std::string original_;
    AddBuffer add_;
    std::vector<Piece> pieces_;
    std::size_t size_ = 0;
    std::vector<Snapshot> undo_;
    std::vector<Snapshot> redo_;
    bool run_open_ = false;         // the last change was an insert
    std::size_t run_pos_ = 0;       // text position where that insert ended
    const char* run_end_ = nullptr; // address just past that insert's bytes
};

