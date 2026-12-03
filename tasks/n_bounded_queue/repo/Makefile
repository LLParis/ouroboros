CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)

build: build/test_bqueue

build/test_bqueue: src/bqueue.cpp tests/test_bqueue.cpp include/bqueue.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/bqueue.cpp tests/test_bqueue.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_bqueue

.PHONY: build test
