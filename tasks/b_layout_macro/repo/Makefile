CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
LIB_FLAGS = -DNDEBUG
DEPS = include/record.hpp include/store.hpp include/wire.hpp Makefile

build: build/test_store

build/store.o: src/store.cpp $(DEPS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(LIB_FLAGS) -c src/store.cpp -o $@

build/index.o: src/index.cpp $(DEPS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(LIB_FLAGS) -DMAX_TAGS=8 -c src/index.cpp -o $@

build/wire.o: src/wire.cpp $(DEPS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(LIB_FLAGS) -c src/wire.cpp -o $@

build/libstore.a: build/store.o build/index.o build/wire.o
	ar rcs $@ $^

build/test_store: tests/test_store.cpp $(DEPS) build/libstore.a
	$(CXX) $(CXXFLAGS) tests/test_store.cpp -Lbuild -lstore -o $@

test: build
	./build/test_store

.PHONY: build test
