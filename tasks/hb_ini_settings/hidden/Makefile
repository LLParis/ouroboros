CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SRCS = ../src/ini.cpp ../src/settings.cpp ../src/schema.cpp ../src/server_config.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(SRCS) -o out/test_hidden
	./out/test_hidden

.PHONY: test
