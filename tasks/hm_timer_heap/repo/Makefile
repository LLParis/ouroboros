CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/slot_table.cpp src/timer_queue.cpp
HDRS = include/handle_heap.hpp include/slot_table.hpp include/timer_queue.hpp

build: build/test_timer_heap

build/test_timer_heap: $(SRCS) tests/test_timer_heap.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_timer_heap.cpp -o $@

test: build
	./build/test_timer_heap

.PHONY: build test

