CC = gcc
CFLAGS = -std=c11 -O1 -g -Wall -Wextra -Werror -pedantic -I../include
CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../src -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CC) $(CFLAGS) -c strict_client.c -o out/strict_client.o
	$(CC) $(CFLAGS) -c ../tests/client.c -o out/client.o
	$(CXX) $(CXXFLAGS) test_hidden.cpp ../src/vault_core.cpp ../src/vault_capi.cpp out/strict_client.o out/client.o -o out/test_hidden
	./out/test_hidden

.PHONY: test
