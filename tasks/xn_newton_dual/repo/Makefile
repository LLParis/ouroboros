CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/dual.cpp src/jacobian.cpp src/newton.cpp

build: build/test_newton

build/test_newton: $(SRC) tests/test_newton.cpp include/dual.hpp include/jacobian.hpp include/newton.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_newton.cpp -o $@

test: build
	./build/test_newton

.PHONY: build test

