CXX = g++
CXXFLAGS = -std=c++20 -O0 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp gauge_unit.cpp ../src/average.cpp ../src/fill.cpp -o out/order_a
	$(CXX) $(CXXFLAGS) ../src/fill.cpp ../src/average.cpp gauge_unit.cpp test_hidden.cpp -o out/order_b
	./out/order_a
	./out/order_b

.PHONY: test
