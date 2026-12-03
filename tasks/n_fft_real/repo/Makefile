CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_fft

build/test_fft: src/fft.cpp tests/test_fft.cpp include/fft.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/fft.cpp tests/test_fft.cpp -o $@

test: build
	./build/test_fft

.PHONY: build test
