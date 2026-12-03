CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRCS = src/presets.cpp src/units.cpp

build: build/test_units

build/test_units: tests/test_units.cpp $(SRCS) include/units.hpp Makefile
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_units.cpp $(SRCS) -o $@

test: build
	./build/test_units

.PHONY: build test
