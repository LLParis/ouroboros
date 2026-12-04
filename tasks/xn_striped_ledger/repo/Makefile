CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)
SRC = src/striped_map.cpp src/ledger.cpp

build: build/test_ledger

build/test_ledger: $(SRC) tests/test_ledger.cpp include/striped_map.hpp include/ledger.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_ledger.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_ledger

.PHONY: build test

