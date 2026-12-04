CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/householder.cpp src/lstsq.cpp

build: build/test_qr

build/test_qr: $(SRC) tests/test_qr.cpp include/matrix.hpp include/householder.hpp include/lstsq.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_qr.cpp -o $@

test: build
	./build/test_qr

.PHONY: build test

