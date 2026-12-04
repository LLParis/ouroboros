CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/events.hpp include/bus.hpp include/scheduler.hpp include/recorder.hpp include/tally.hpp
SRCS = src/bus.cpp src/scheduler.cpp src/recorder.cpp src/tally.cpp

build: build/test_bus

build/test_bus: tests/test_bus.cpp $(SRCS) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_bus.cpp $(SRCS) -o $@

test: build
	./build/test_bus

.PHONY: build test
