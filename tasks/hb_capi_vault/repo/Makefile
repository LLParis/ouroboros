CC = gcc
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Iinclude
CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Iinclude -Isrc $(EXTRA)
HEADERS = include/vault.h src/vault_core.hpp
OBJS = build/vault_core.o build/vault_capi.o build/client.o

build: build/test_vault

build/client.o: tests/client.c include/vault.h
	mkdir -p build
	$(CC) $(CFLAGS) -c tests/client.c -o $@

build/%.o: src/%.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/test_vault: tests/test_vault.cpp $(OBJS) $(HEADERS)
	$(CXX) $(CXXFLAGS) tests/test_vault.cpp $(OBJS) -o $@

test: build
	./build/test_vault

.PHONY: build test
