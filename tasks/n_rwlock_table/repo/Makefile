CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)
SRC = src/rwlock.cpp src/table.cpp

build: build/test_table

build/test_table: $(SRC) tests/test_table.cpp include/rwlock.hpp include/table.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_table.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_table

.PHONY: build test
