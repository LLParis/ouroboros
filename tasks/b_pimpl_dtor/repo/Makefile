CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_journal

build/test_journal: tests/test_journal.cpp src/journal.cpp include/journal.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_journal.cpp src/journal.cpp -o $@

test: build
	./build/test_journal

.PHONY: build test
