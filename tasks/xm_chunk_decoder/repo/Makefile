CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)
SRC = src/chunk_decoder.cpp src/chunk_size.cpp

build: build/test_chunks

build/test_chunks: $(SRC) tests/test_chunks.cpp include/chunk_decoder.hpp include/chunk_size.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_chunks.cpp -o $@

test: build
	./build/test_chunks

.PHONY: build test

