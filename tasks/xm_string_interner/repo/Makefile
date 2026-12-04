CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_interner

build/test_interner: src/interner.cpp tests/test_interner.cpp include/interner.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/interner.cpp tests/test_interner.cpp -o $@

test: build
	./build/test_interner

.PHONY: build test

