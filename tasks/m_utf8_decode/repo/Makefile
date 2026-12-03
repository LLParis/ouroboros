CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_utf8

build/test_utf8: src/utf8.cpp tests/test_utf8.cpp include/utf8.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/utf8.cpp tests/test_utf8.cpp -o $@

test: build
	./build/test_utf8

.PHONY: build test

