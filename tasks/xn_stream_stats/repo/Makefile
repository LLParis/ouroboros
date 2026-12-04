CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
SRC = src/compensated.cpp src/running_stats.cpp src/covariance.cpp

build: build/test_stats

build/test_stats: $(SRC) tests/test_stats.cpp include/compensated.hpp include/running_stats.hpp include/covariance.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) tests/test_stats.cpp -o $@

test: build
	./build/test_stats

.PHONY: build test

