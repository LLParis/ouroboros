CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
UNITS = unit_bytes_first.cpp unit_bytes_only.cpp unit_budget_only.cpp unit_pager_only.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(UNITS) ../src/budget.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
