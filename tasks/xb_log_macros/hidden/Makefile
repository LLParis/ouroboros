CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/engine.cpp ../src/parser.cpp ../src/audit.cpp ../src/sink.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp unit_quiet.cpp nested/dir/unit_verbose.cpp $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
