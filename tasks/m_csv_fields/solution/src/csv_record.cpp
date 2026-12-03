#include "csv_record.hpp"

#include <stdexcept>

CsvRecord::CsvRecord(std::string_view line) {
    if (!line.empty() && line.back() == '\n') {
        line.remove_suffix(1);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    }
    enum class State { FieldStart, Plain, Quoted, QuoteSeen };
    State state = State::FieldStart;
    std::size_t begin = 0;
    bool bad = false;
    for (char c : line) {
        switch (state) {
            case State::FieldStart:
                if (c == '"') {
                    state = State::Quoted;
                    break;
                }
                [[fallthrough]];
            case State::Plain:
                if (c == ',') {
                    finish_field(begin);
                    begin = text_.size();
                    state = State::FieldStart;
                } else if (c == '"' || c == '\r' || c == '\n') {
                    bad = true;
                } else {
                    text_ += c;
                    state = State::Plain;
                }
                break;
            case State::Quoted:
                if (c == '"') state = State::QuoteSeen;
                else text_ += c;
                break;
            case State::QuoteSeen:
                if (c == '"') {
                    text_ += c;
                    state = State::Quoted;
                } else if (c == ',') {
                    finish_field(begin);
                    begin = text_.size();
                    state = State::FieldStart;
                } else {
                    bad = true;
                }
                break;
        }
        if (bad) break;
    }
    if (bad || state == State::Quoted) {
        spans_.clear();
        text_.clear();
        return;
    }
    finish_field(begin);
    ok_ = true;
}

void CsvRecord::finish_field(std::size_t begin) { spans_.push_back({begin, text_.size() - begin}); }

std::string_view CsvRecord::field(std::size_t i) const {
    if (i >= size()) throw std::out_of_range("CsvRecord::field");
    return std::string_view(text_).substr(spans_[i].first, spans_[i].second);
}

std::vector<std::string> CsvRecord::to_strings() const {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < size(); ++i) out.emplace_back(field(i));
    return out;
}

