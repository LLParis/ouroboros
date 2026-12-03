CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_nucleus

build/test_nucleus: src/nucleus.cpp tests/test_nucleus.cpp include/nucleus.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/nucleus.cpp tests/test_nucleus.cpp -o $@

test: build
	./build/test_nucleus

.PHONY: build test
