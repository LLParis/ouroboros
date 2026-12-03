CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Werror -I../include -I../tests $(EXTRA)
SRCS = ../src/stages.cpp ../src/tariff.cpp ../src/lanes.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(SRCS) -o out/test_hidden
	./out/test_hidden

.PHONY: test
