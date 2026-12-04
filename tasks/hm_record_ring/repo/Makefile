CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/byte_ring.cpp src/log_reader.cpp src/record_log.cpp
HDRS = include/byte_ring.hpp include/log_reader.hpp include/record_log.hpp

build: build/test_record_ring

build/test_record_ring: $(SRCS) tests/test_record_ring.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_record_ring.cpp -o $@

test: build
	./build/test_record_ring

.PHONY: build test

