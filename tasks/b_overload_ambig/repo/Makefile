CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_row

build/test_row: tests/test_row.cpp src/row.cpp include/row.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_row.cpp src/row.cpp -o $@

test: build
	./build/test_row

.PHONY: build test
