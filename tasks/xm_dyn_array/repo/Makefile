CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_dyn_array

build/test_dyn_array: src/tracked.cpp tests/test_dyn_array.cpp include/dyn_array.hpp include/raw_buffer.hpp include/tracked.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/tracked.cpp tests/test_dyn_array.cpp -o $@

test: build
	./build/test_dyn_array

.PHONY: build test

