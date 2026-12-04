CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -DKV_MAX_KEY=12 -I../include -I../tests $(EXTRA)
LINK = -L../build -Wl,--whole-archive -lquery -Wl,--no-whole-archive -lstore -lbase

test:
	$(MAKE) -C .. build
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(LINK) -o out/test_hidden
	@./out/test_hidden; a=$$?; sh tool_checks.sh; b=$$?; exit $$((a + b))

.PHONY: test
