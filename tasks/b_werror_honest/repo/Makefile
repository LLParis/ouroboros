CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Werror -Iinclude $(EXTRA)
HEADERS = include/shop.hpp include/items.hpp
OBJS = build/pricing.o build/scan.o build/report.o build/items.o

build: build/test_shop

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_shop: tests/test_shop.cpp $(HEADERS) $(OBJS)
	$(CXX) $(CXXFLAGS) tests/test_shop.cpp $(OBJS) -o $@

test: build
	./build/test_shop

.PHONY: build test
