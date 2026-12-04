CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/builtin_case.cpp ../src/builtin_text.cpp ../src/builtin_code.cpp unit_client.cpp unit_more.cpp ../src/pipeline.cpp ../src/registry.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
