CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

build: build/test_slots

build/test_slots: src/slot_map.cpp tests/test_slots.cpp include/slot_map.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) src/slot_map.cpp tests/test_slots.cpp -o $@

test: build
	./build/test_slots

.PHONY: build test

