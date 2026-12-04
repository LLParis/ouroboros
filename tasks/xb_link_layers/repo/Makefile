# Contract of this build:
#
#   * make build produces build/libbase.a (text.o), build/libstore.a (store.o) and
#     build/libquery.a (query.o and every exporter), and the programs build/kv_tool and
#     build/test_kv. Both programs get the code of src/ from the three libraries.
#   * LIMITS is the build setting of include/base.hpp. Every object file that goes into a
#     library or a program is compiled with it.
#   * After a file in include/ or src/ has changed, make build brings every library and
#     program that depends on it up to date.
#   * Both programs offer every exporter that libquery.a contains.

CXX = g++
LIMITS = -DKV_MAX_KEY=12
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude $(EXTRA)
HEADERS = include/base.hpp include/store.hpp include/query.hpp

BASE_OBJS = build/text.o
STORE_OBJS = build/store.o
QUERY_OBJS = build/query.o build/export_json.o build/export_csv.o
LIBS = build/libbase.a build/libstore.a build/libquery.a

# How a program links the three libraries.
LINK = -Lbuild -lquery -lstore -lbase

build: build/kv_tool build/test_kv

build/%.o: src/%.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/store.o: src/store.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(LIMITS) -c $< -o $@

build/libbase.a: $(BASE_OBJS)
	ar rcs $@ $^

build/libstore.a: $(STORE_OBJS)
	ar rcs $@ $^

build/libquery.a: $(QUERY_OBJS)
	ar rcs $@ $^

build/kv_tool: build/main.o $(LIBS)
	$(CXX) $(CXXFLAGS) build/main.o $(LINK) -o $@

build/test_kv: tests/test_kv.cpp $(LIBS)
	$(CXX) $(CXXFLAGS) tests/test_kv.cpp $(LINK) -o $@

test: build
	./build/test_kv

.PHONY: build test
