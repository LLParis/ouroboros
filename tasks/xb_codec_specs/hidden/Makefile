CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
UNITS = unit_codec_only.cpp unit_text_first.cpp unit_geometry_only.cpp unit_record_only.cpp
SOURCES = ../src/record.cpp ../src/settings.cpp

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(UNITS) $(SOURCES) -o out/test_hidden
	./out/test_hidden

.PHONY: test
