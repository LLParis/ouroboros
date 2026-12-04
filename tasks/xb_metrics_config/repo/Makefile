CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/metrics_config.hpp include/series.hpp include/limits.hpp include/store.hpp \
	      include/report.hpp include/alert.hpp
SOURCES = src/alert.cpp src/report.cpp src/store.cpp

build: build/test_metrics

build/test_metrics: tests/test_metrics.cpp $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) tests/test_metrics.cpp $(SOURCES) -o $@

test: build
	./build/test_metrics

.PHONY: build test
