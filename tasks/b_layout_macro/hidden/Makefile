CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) -DNDEBUG -c ../src/store.cpp -o out/store.o
	$(CXX) $(CXXFLAGS) -DNDEBUG -c ../src/index.cpp -o out/index.o
	$(CXX) $(CXXFLAGS) -DNDEBUG -c ../src/wire.cpp -o out/wire.o
	$(CXX) $(CXXFLAGS) -c client_a.cpp -o out/client_a.o
	$(CXX) $(CXXFLAGS) -DNDEBUG -c client_b.cpp -o out/client_b.o
	$(CXX) $(CXXFLAGS) -DWIRE_EXTENDED -c client_c.cpp -o out/client_c.o
	$(CXX) $(CXXFLAGS) test_hidden.cpp out/*.o -o out/test_hidden
	./out/test_hidden

.PHONY: test
