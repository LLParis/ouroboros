CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Werror -Iinclude $(EXTRA)
SRCS = src/stages.cpp src/tariff.cpp src/lanes.cpp

build: build/test_parcel

build/test_parcel: tests/test_parcel.cpp $(SRCS) include/parcel.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_parcel.cpp $(SRCS) -o $@

test: build
	./build/test_parcel

.PHONY: build test
