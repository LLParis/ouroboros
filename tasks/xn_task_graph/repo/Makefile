CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)
SRC = src/task_graph.cpp src/ready_queue.cpp src/executor.cpp

build: build/test_graph

build/test_graph: $(SRC) tests/test_graph.cpp include/task_graph.hpp include/ready_queue.hpp include/executor.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_graph.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_graph

.PHONY: build test

