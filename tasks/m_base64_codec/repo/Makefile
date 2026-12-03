CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_b64

build/test_b64: src/b64.cpp tests/test_b64.cpp include/b64.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/b64.cpp tests/test_b64.cpp -o $@

test: build
	./build/test_b64

.PHONY: build test

