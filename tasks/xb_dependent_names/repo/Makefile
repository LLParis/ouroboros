CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/tally/keys.hpp include/tally/store.hpp include/tally/algo.hpp include/tally/bag.hpp

build: build/test_tally

build/test_tally: tests/test_tally.cpp src/keys.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_tally.cpp src/keys.cpp -o $@

test: build
	./build/test_tally

.PHONY: build test
