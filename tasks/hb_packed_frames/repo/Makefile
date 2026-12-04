CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/pack/buffer.hpp include/pack/format.hpp include/model.hpp include/archive.hpp
SRCS = src/buffer.cpp src/model.cpp src/archive.cpp

build: build/test_pack

build/test_pack: tests/test_pack.cpp $(SRCS) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_pack.cpp $(SRCS) -o $@

test: build
	./build/test_pack

.PHONY: build test
