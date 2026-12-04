#include "log_reader.hpp"

#include <algorithm>

LogReader::LogReader(const RecordLog& log) : log_(&log), seq_(log.oldest_seq()) {}

LogReader::Status LogReader::next(std::string& out) {
    const std::uint64_t oldest = log_->oldest_seq();
    if (seq_ < oldest) {
        missed_ += oldest - seq_;
        seq_ = oldest;
        return Status::Lapped;
    }
    if (seq_ >= log_->next_seq()) return Status::CaughtUp;
    if (!log_->get(seq_, out)) return Status::CaughtUp;
    ++seq_;
    return Status::Record;
}

std::size_t LogReader::drain(std::vector<std::string>& out) {
    std::size_t added = 0;
    std::string one;
    for (;;) {
        const Status status = next(one);
        if (status == Status::CaughtUp) break;
        if (status == Status::Lapped) continue;
        out.push_back(one);
        ++added;
    }
    return added;
}

std::size_t LogReader::pending() const {
    const std::uint64_t from = std::max(seq_, log_->oldest_seq());
    return static_cast<std::size_t>(log_->next_seq() - from);
}

