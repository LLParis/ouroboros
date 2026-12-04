CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/cell_store.cpp src/journal.cpp src/txn.cpp
HDRS = include/cell_store.hpp include/journal.hpp include/txn.hpp

build: build/test_undo_journal

build/test_undo_journal: $(SRCS) tests/test_undo_journal.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_undo_journal.cpp -o $@

test: build
	./build/test_undo_journal

.PHONY: build test

