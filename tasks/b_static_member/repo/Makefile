CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/quota.hpp include/counted.hpp
SRCS = src/quota.cpp src/audit.cpp

build: build/test_quota

build/test_quota: tests/test_quota.cpp $(SRCS) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_quota.cpp $(SRCS) -o $@

test: build
	./build/test_quota

.PHONY: build test
