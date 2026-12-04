CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp old_client.cpp ../src/codec_v1.cpp ../src/codec_v2.cpp -o out/test_hidden
	./out/test_hidden

.PHONY: test
