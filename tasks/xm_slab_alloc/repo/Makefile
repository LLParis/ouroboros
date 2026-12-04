CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_slab

build/test_slab: src/slab.cpp tests/test_slab.cpp include/slab.hpp include/object_pool.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/slab.cpp tests/test_slab.cpp -o $@

test: build
	./build/test_slab

.PHONY: build test

