CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_hqr

build/test_hqr: src/hqr.cpp tests/test_hqr.cpp include/hqr.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/hqr.cpp tests/test_hqr.cpp -o $@

test: build
	./build/test_hqr

.PHONY: build test
