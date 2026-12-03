CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_date

build/test_date: src/date.cpp tests/test_date.cpp include/date.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/date.cpp tests/test_date.cpp -o $@

test: build
	./build/test_date

.PHONY: build test

