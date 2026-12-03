CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_normlayer

build/test_normlayer: src/normlayer.cpp tests/test_normlayer.cpp include/normlayer.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/normlayer.cpp tests/test_normlayer.cpp -o $@

test: build
	./build/test_normlayer

.PHONY: build test
