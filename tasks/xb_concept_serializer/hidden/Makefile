CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/text.cpp ../src/shop.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
