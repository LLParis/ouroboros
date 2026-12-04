CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/fft.cpp src/realfft.cpp src/spectral.cpp src/convolve.cpp

build: build/test_fft

build/test_fft: $(SRC) tests/test_fft.cpp include/fft.hpp include/realfft.hpp include/spectral.hpp include/convolve.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_fft.cpp -o $@

test: build
	./build/test_fft

.PHONY: build test

