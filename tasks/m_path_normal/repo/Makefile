CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_paths

build/test_paths: src/pathnorm.cpp tests/test_paths.cpp include/pathnorm.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/pathnorm.cpp tests/test_paths.cpp -o $@

test: build
	./build/test_paths

.PHONY: build test

