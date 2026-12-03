CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_glob

build/test_glob: src/glob.cpp tests/test_glob.cpp include/glob.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/glob.cpp tests/test_glob.cpp -o $@

test: build
	./build/test_glob

.PHONY: build test

