#include "csv_record.hpp"

#include <stdexcept>

CsvRecord::CsvRecord(std::string_view line) {
    if (!line.empty() && line.back() == '\n') line.remove_suffix(1);
    enum class State { FieldStart, Plain, Quoted, QuoteSeen };
    State state = State::FieldStart;
    std::size_t begin = 0;
    for (char c : line) {
        switch (state) {
            case State::FieldStart:
                if (c == '"') {
                    state = State::Quoted;
                } else if (c == ',') {
                    finish_field(begin);
                    begin = text_.size();
                } else {
                    text_ += c;
                    state = State::Plain;
                }
                break;
            case State::Plain:
                if (c == ',') {
                    finish_field(begin);
                    begin = text_.size();
                    state = State::FieldStart;
                } else {
                    text_ += c;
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
                    text_ += c;
                    state = State::Plain;
                }
                break;
        }
    }
    if (state == State::Quoted) {
        fields_.clear();
        text_.clear();
        return;
    }
    if (state != State::FieldStart) finish_field(begin);
    ok_ = true;
}

void CsvRecord::finish_field(std::size_t begin) { fields_.push_back(std::string_view(text_).substr(begin)); }

std::string_view CsvRecord::field(std::size_t i) const {
    if (i >= size()) throw std::out_of_range("CsvRecord::field");
    return fields_[i];
}

std::vector<std::string> CsvRecord::to_strings() const {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < size(); ++i) out.emplace_back(field(i));
    return out;
}

