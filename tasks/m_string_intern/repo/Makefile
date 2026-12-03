CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)
SRC = src/intern.cpp src/config.cpp

build: build/test_intern

build/test_intern: $(SRC) tests/test_intern.cpp include/intern.hpp include/config.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_intern.cpp -o $@

test: build
	./build/test_intern

.PHONY: build test

