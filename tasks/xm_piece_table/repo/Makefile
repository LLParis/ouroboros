CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_piece_table

build/test_piece_table: src/add_buffer.cpp src/piece_table.cpp tests/test_piece_table.cpp include/add_buffer.hpp include/piece_table.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/add_buffer.cpp src/piece_table.cpp tests/test_piece_table.cpp -o $@

test: build
	./build/test_piece_table

.PHONY: build test

