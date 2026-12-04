CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/gk15.cpp src/quad.cpp

build: build/test_quad

build/test_quad: $(SRC) tests/test_quad.cpp include/gk15.hpp include/quad.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_quad.cpp -o $@

test: build
	./build/test_quad

.PHONY: build test

