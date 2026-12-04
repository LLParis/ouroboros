CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=thread -pthread $(EXTRA)
SRC = src/reorder_buffer.cpp src/job_queue.cpp src/ordered_map.cpp
HDR = include/reorder_buffer.hpp include/job_queue.hpp include/ordered_map.hpp

build: build/test_pipeline

build/test_pipeline: $(SRC) $(HDR) tests/test_pipeline.cpp tests/watchdog.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_pipeline.cpp -o $@

test: build
	setarch x86_64 -R ./build/test_pipeline

.PHONY: build test
