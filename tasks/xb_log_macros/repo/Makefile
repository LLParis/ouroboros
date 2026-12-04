CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/log.hpp include/log_config.hpp include/sink.hpp include/engine.hpp include/parser.hpp
SOURCES = src/engine.cpp src/parser.cpp src/audit.cpp src/sink.cpp

build: build/test_log

build/test_log: tests/test_log.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_log.cpp $(SOURCES) -o $@

test: build
	./build/test_log

.PHONY: build test
