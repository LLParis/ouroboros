CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -Werror -I../include -I../tests $(EXTRA)
SRCS = ../src/pricing.cpp ../src/scan.cpp ../src/report.cpp ../src/items.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(SRCS) -o out/test_hidden
	./out/test_hidden

.PHONY: test
