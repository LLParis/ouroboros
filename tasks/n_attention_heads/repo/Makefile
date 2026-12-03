CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_attention

build/test_attention: src/attention.cpp tests/test_attention.cpp include/attention.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/attention.cpp tests/test_attention.cpp -o $@

test: build
	./build/test_attention

.PHONY: build test
