CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_cow_string

build/test_cow_string: src/shared_buf.cpp src/cow_string.cpp tests/test_cow_string.cpp include/shared_buf.hpp include/cow_string.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/shared_buf.cpp src/cow_string.cpp tests/test_cow_string.cpp -o $@

test: build
	./build/test_cow_string

.PHONY: build test

