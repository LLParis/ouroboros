# tally build
#
# Targets:
#   build    build/tally (the program) and build/test_tally (the unit tests)
#   tally    build/tally only
#   gen      build/gen/config.hpp only
#   test     builds, runs build/test_tally, then the rebuild checks of tests/rebuild.sh
#   clean    removes build/
#
# Every src/NAME.cpp compiles to the object build/obj/NAME.o, and tests/test_tally.cpp to
# build/obj/test_tally.o. build/gen/config.hpp is generated from config.def by
# tools/gen_config.sh; sources include it as "config.hpp".
#
# B1  Every target above, and every object, can be built from a tree that has no build/
#     directory, with any number of parallel jobs.
# B2  After a change to anything an object is compiled from (its source file, any header
#     it includes directly or indirectly, the settings in config.def) the next build
#     recompiles that object and relinks every program that uses it, so the programs
#     always do what the current files say.
# B3  An object is recompiled only when something it is compiled from has changed, or
#     under B6. A build with nothing changed since the last build compiles nothing, links
#     nothing and leaves config.hpp as it is.
# B4  config.hpp is rewritten only when its content changes: touching config.def or
#     tools/gen_config.sh, or editing only comments in config.def, compiles nothing.
# B5  EXTRA holds extra compiler flags given on the command line, for example
#     `make build EXTRA=-DTALLY_TRACE`. It is passed to every compile and link command.
# B6  A build whose compile flags (EXTRA included) differ from those of the previous
#     build recompiles every object.
# B7  A header that no file includes any more may be deleted; the next build still works.

CXX = g++
CXXFLAGS = -std=c++20 -O1 -Wall -Wextra
CPPFLAGS = -Iinclude -Ibuild/gen
GEN = build/gen/config.hpp
OBJS = build/obj/tally.o build/obj/format.o build/obj/info.o

build: build/tally build/test_tally

tally: build/tally

build/obj/%.o: src/%.cpp
	mkdir -p build/obj
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

build/obj/test_tally.o: tests/test_tally.cpp
	mkdir -p build/obj
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -Itests -c $< -o $@

$(GEN): config.def tools/gen_config.sh dirs
	sh tools/gen_config.sh config.def > $@

dirs:
	mkdir -p build/gen build/obj

gen: $(GEN)

build/tally: build/obj/main.o $(OBJS)
	$(CXX) $(CXXFLAGS) $(EXTRA) $^ -o $@

build/test_tally: build/obj/test_tally.o $(OBJS)
	$(CXX) $(CXXFLAGS) $(EXTRA) $^ -o $@

test: build
	./build/test_tally; status=$$?; sh tests/rebuild.sh || status=1; exit $$status

clean:
	rm -rf build

.PHONY: build tally gen dirs test clean
