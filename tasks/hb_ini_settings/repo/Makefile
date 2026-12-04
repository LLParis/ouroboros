CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/ini.hpp include/settings.hpp include/schema.hpp include/server_config.hpp
OBJS = build/ini.o build/settings.o build/schema.o build/server_config.o

build: build/test_settings

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_settings: tests/test_settings.cpp $(OBJS) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_settings.cpp $(OBJS) -o $@

test: build
	./build/test_settings

.PHONY: build test
