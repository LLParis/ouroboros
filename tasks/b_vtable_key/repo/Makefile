CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)

build: build/test_sensor

build/test_sensor: tests/test_sensor.cpp src/sensor.cpp include/sensor.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_sensor.cpp src/sensor.cpp -o $@

test: build
	./build/test_sensor

.PHONY: build test
