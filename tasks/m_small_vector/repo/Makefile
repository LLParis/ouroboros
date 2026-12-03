CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_vec

build/test_vec: src/words.cpp tests/test_vec.cpp include/small_vec.hpp include/words.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/words.cpp tests/test_vec.cpp -o $@

test: build
	./build/test_vec

.PHONY: build test

