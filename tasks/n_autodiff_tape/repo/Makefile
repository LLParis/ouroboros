CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_tape

build/test_tape: src/tape.cpp tests/test_tape.cpp include/tape.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/tape.cpp tests/test_tape.cpp -o $@

test: build
	./build/test_tape

.PHONY: build test
