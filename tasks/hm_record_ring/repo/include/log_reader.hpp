#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "record_log.hpp"

// Reads the records of a RecordLog one after another while the log keeps
// changing. A reader refers to records by sequence number only, so nothing
// the log does can leave it pointing at memory that is gone. The log must
// outlive the reader.
class LogReader {
public:
    enum class Status { Record, CaughtUp, Lapped };

    // Starts at the oldest record the log holds now.
    explicit LogReader(const RecordLog& log);

    // Record:   out receives the next unread record and the reader moves on.
    // CaughtUp: there is nothing the reader has not read. out is untouched.
    // Lapped:   records the reader had not read yet have left the log, by
    //           being dropped or popped. out is untouched, missed() grows by
    //           the number of those records, and the reader continues with
    //           the oldest record the log still holds, or with the next one
    //           to be stored when the log holds none. Each lost stretch of
    //           records is reported by exactly one Lapped result.
    Status next(std::string& out);

    // Reads every record that next() would return from here on into out, in
    // order, and returns how many it added. A Lapped result on the way is
    // absorbed: missed() grows as usual and reading continues.
    std::size_t drain(std::vector<std::string>& out);

    // Total number of records this reader has lost so far.
    std::uint64_t missed() const { return missed_; }
    // Sequence number of the record the reader will try to read next.
    std::uint64_t position() const { return seq_; }
    // Number of records now in the log that the reader has not read.
    std::size_t pending() const;

private:
    const RecordLog* log_;
    std::uint64_t seq_;
    std::uint64_t missed_ = 0;
};

