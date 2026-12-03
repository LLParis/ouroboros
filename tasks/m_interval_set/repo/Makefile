CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_intervals

build/test_intervals: src/interval_set.cpp tests/test_intervals.cpp include/interval_set.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/interval_set.cpp tests/test_intervals.cpp -o $@

test: build
	./build/test_intervals

.PHONY: build test

