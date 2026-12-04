#include "piece_table.hpp"

#include <algorithm>
#include <stdexcept>

PieceTable::PieceTable(std::string_view original, std::size_t chunk_size)
    : original_(original), add_(chunk_size), size_(original.size()) {
    if (!original_.empty()) pieces_.push_back(Piece{original_.data(), original_.size()});
}

PieceTable::PieceTable(const PieceTable& o) : PieceTable(o.text(), o.add_.chunk_size()) {}

std::string PieceTable::text() const {
    std::string out;
    out.reserve(size_);
    for (const Piece& p : pieces_) out.append(p.ptr, p.len);
    return out;
}

std::string PieceTable::substr(std::size_t pos, std::size_t len) const {
    if (pos > size_) throw std::out_of_range("PieceTable::substr");
    len = std::min(len, size_ - pos);
    std::string out;
    out.reserve(len);
    std::size_t start = 0;
    for (const Piece& p : pieces_) {
        std::size_t end = start + p.len;
        std::size_t from = std::max(start, pos), to = std::min(end, pos + len);
        if (from < to) out.append(p.ptr + (from - start), to - from);
        start = end;
    }
    return out;
}

PieceTable::Spot PieceTable::locate(std::size_t pos) const {
    std::size_t start = 0;
    for (std::size_t i = 0; i < pieces_.size(); ++i) {
        if (pos < start + pieces_[i].len) return Spot{i, pos - start};
        start += pieces_[i].len;
    }
    return Spot{pieces_.size(), 0};
}

void PieceTable::remember() {
    undo_.push_back(Snapshot{pieces_, size_});
    redo_.clear();
}

void PieceTable::insert(std::size_t pos, std::string_view text) {
    if (pos > size_) throw std::out_of_range("PieceTable::insert");
    if (text.empty()) return;
    const char* stored = add_.append(text);
    remember();
    Spot at = locate(pos);
    if (run_open_ && pos == run_pos_ && stored == run_end_) {
        pieces_[at.index - 1].len += text.size();
    } else if (at.offset == 0) {
        pieces_.insert(pieces_.begin() + static_cast<std::ptrdiff_t>(at.index), Piece{stored, text.size()});
    } else {
        Piece whole = pieces_[at.index];
        Piece left{whole.ptr, at.offset};
        Piece right{whole.ptr + at.offset, whole.len - at.offset};
        pieces_[at.index] = left;
        auto next = pieces_.begin() + static_cast<std::ptrdiff_t>(at.index) + 1;
        next = pieces_.insert(next, right);
        pieces_.insert(next, Piece{stored, text.size()});
    }
    size_ += text.size();
    run_open_ = true;
    run_pos_ = pos + text.size();
    run_end_ = stored + text.size();
}

void PieceTable::erase(std::size_t pos, std::size_t len) {
    if (pos > size_) throw std::out_of_range("PieceTable::erase");
    len = std::min(len, size_ - pos);
    std::size_t stop = pos + len;
    if (len == 0) return;
    remember();
    run_open_ = false;
    std::vector<Piece> kept;
    kept.reserve(pieces_.size() + 1);
    std::size_t start = 0;
    for (const Piece& p : pieces_) {
        std::size_t end = start + p.len;
        if (start < pos) kept.push_back(Piece{p.ptr, std::min(end, pos) - start});
        if (end > stop) {
            std::size_t from = std::max(start, stop);
            kept.push_back(Piece{p.ptr + (from - start), end - from});
        }
        start = end;
    }
    pieces_.swap(kept);
    size_ -= len;
}

bool PieceTable::undo() {
    if (undo_.empty()) return false;
    redo_.push_back(Snapshot{pieces_, size_});
    pieces_ = undo_.back().pieces;
    size_ = undo_.back().size;
    undo_.pop_back();
    run_open_ = false;
    return true;
}

bool PieceTable::redo() {
    if (redo_.empty()) return false;
    undo_.push_back(Snapshot{pieces_, size_});
    pieces_ = redo_.back().pieces;
    size_ = redo_.back().size;
    redo_.pop_back();
    run_open_ = false;
    return true;
}

