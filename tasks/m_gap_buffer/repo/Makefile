CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_gap

build/test_gap: src/gap_buffer.cpp tests/test_gap.cpp include/gap_buffer.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/gap_buffer.cpp tests/test_gap.cpp -o $@

test: build
	./build/test_gap

.PHONY: build test

