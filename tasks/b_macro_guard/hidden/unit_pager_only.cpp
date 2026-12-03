#include "pager.hpp"

long last_page_with_only_pager() { return Pager(100, 7).page_of(100000); }
