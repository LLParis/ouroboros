CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)

build: build/test_scan

build/test_scan: src/barrier.cpp tests/test_scan.cpp include/barrier.hpp include/scan.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/barrier.cpp tests/test_scan.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_scan

.PHONY: build test
