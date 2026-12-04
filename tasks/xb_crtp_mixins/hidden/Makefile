CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/chain.cpp ../src/filters.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp unit_client.cpp $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
