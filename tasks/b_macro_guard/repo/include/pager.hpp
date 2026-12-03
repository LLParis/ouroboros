#ifndef PAGER_HPP
#define PAGER_HPP

#include <algorithm>

// Maps byte offsets to the pages of a file with a fixed number of pages.
class Pager {
public:
    Pager(long page_bytes, long pages) : page_bytes_(page_bytes), pages_(pages) {}

    long pages() const { return pages_; }

    // The page that holds `offset`. Offsets before the file count as page 0, and offsets
    // past its end as the last page.
    long page_of(long offset) const { return std::clamp(offset / page_bytes_, 0L, pages_ - 1); }

    // The first byte of `page`.
    long start_of(long page) const { return page * page_bytes_; }

private:
    long page_bytes_;
    long pages_;
};

#endif
