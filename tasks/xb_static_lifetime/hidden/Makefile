CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/app.cpp ../src/service.cpp ../src/resource.cpp ../src/journal_instance.cpp ../src/journal.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) unit_late.cpp unit_early.cpp test_hidden.cpp $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
