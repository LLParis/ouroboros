CXX = g++
CXXFLAGS = -std=c++20 -O1 -Wall -Wextra -I../include -I../build/gen -I../tests

test:
	$(MAKE) -C .. tally >make_tally.log 2>&1 || { tail -20 make_tally.log; exit 1; }
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp ../src/tally.cpp ../src/format.cpp ../src/info.cpp -o out/test_hidden
	./out/test_hidden; status=$$?; sh rebuild_hidden.sh .. || status=1; exit $$status

.PHONY: test
