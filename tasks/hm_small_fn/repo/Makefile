CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/event_bus.cpp src/fn_storage.cpp
HDRS = include/event_bus.hpp include/fn_storage.hpp include/small_fn.hpp

build: build/test_small_fn

build/test_small_fn: $(SRCS) tests/test_small_fn.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_small_fn.cpp -o $@

test: build
	./build/test_small_fn

.PHONY: build test

