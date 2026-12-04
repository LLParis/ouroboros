CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/cell.cpp src/counted.cpp
HDRS = include/cell.hpp include/counted.hpp

build: build/test_cell

build/test_cell: $(SRCS) tests/test_cell.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_cell.cpp -o $@

test: build
	./build/test_cell

.PHONY: build test

