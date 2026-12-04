CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/table.cpp ../src/report.cpp ../src/inventory.cpp ../src/show_builtin.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp unit_builtin_only.cpp unit_other.cpp $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
