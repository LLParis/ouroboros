CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) -c ../src/units.cpp -o out/units.o
	$(CXX) $(CXXFLAGS) -c ../src/presets.cpp -o out/presets.o
	$(CXX) $(CXXFLAGS) -c client_early.cpp -o out/client_early.o
	$(CXX) $(CXXFLAGS) -c second_unit.cpp -o out/second_unit.o
	$(CXX) $(CXXFLAGS) -c test_hidden.cpp -o out/test_hidden.o
	$(CXX) $(CXXFLAGS) out/client_early.o out/presets.o out/units.o out/second_unit.o out/test_hidden.o -o out/order_a
	$(CXX) $(CXXFLAGS) out/test_hidden.o out/second_unit.o out/units.o out/presets.o out/client_early.o -o out/order_b
	./out/order_a
	./out/order_b

.PHONY: test
