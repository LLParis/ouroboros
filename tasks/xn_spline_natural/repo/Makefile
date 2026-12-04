CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/tridiag.cpp src/locate.cpp src/spline.cpp

build: build/test_spline

build/test_spline: $(SRC) tests/test_spline.cpp include/tridiag.hpp include/locate.hpp include/spline.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_spline.cpp -o $@

test: build
	./build/test_spline

.PHONY: build test

