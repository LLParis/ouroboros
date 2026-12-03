CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_add

build/test_add: src/add.cpp tests/test_add.cpp include/add.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/add.cpp tests/test_add.cpp -o $@

test: build
	./build/test_add

.PHONY: build test
