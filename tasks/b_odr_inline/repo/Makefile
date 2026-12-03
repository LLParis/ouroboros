CXX = g++
CXXFLAGS = -std=c++20 -O0 -g -Wall -Wextra -Iinclude $(EXTRA)
SRCS = src/average.cpp src/fill.cpp

build: build/test_dial

build/test_dial: tests/test_dial.cpp $(SRCS) include/dial.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_dial.cpp $(SRCS) -o $@

test: build
	./build/test_dial

.PHONY: build test
