CC = gcc
CXX = g++
CFLAGS = -std=c11 -O0 -g -Wall -Wextra -I../include $(EXTRA)
CXXFLAGS = -std=c++20 -O0 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CC) $(CFLAGS) -c ../src/mathkit.c -o out/mathkit.o
	$(CC) $(CFLAGS) -c client.c -o out/client.o
	$(CXX) $(CXXFLAGS) -c ../src/notes.cpp -o out/notes.o
	$(CXX) $(CXXFLAGS) test_hidden.cpp out/mathkit.o out/client.o out/notes.o -o out/test_hidden
	./out/test_hidden

.PHONY: test
