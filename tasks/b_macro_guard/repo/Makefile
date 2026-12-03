CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/bytes.hpp include/budget.hpp include/pager.hpp

build: build/test_bytes

build/test_bytes: tests/test_bytes.cpp src/budget.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_bytes.cpp src/budget.cpp -o $@

test: build
	./build/test_bytes

.PHONY: build test
