CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -fsanitize=address,undefined -fno-omit-frame-pointer $(EXTRA)

SRCS = src/asset.cpp src/asset_cache.cpp src/ref.cpp
HDRS = include/asset.hpp include/asset_cache.hpp include/ref.hpp

build: build/test_ref_cache

build/test_ref_cache: $(SRCS) tests/test_ref_cache.cpp $(HDRS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) tests/test_ref_cache.cpp -o $@

test: build
	./build/test_ref_cache

.PHONY: build test

