CXX = g++
CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -I../include -I../tests $(EXTRA)
SOURCES = ../src/alert.cpp ../src/report.cpp ../src/store.cpp
UNITS = unit_series_only.cpp unit_report_only.cpp unit_alert_only.cpp
OTHER = -DMETRICS_HISTORY=6 -DMETRICS_TRACK_RANGE=0

test:
	mkdir -p out
	$(CXX) $(CXXFLAGS) test_hidden.cpp $(UNITS) $(SOURCES) -o out/test_hidden
	$(CXX) $(CXXFLAGS) $(OTHER) test_other.cpp $(SOURCES) -o out/test_other
	@if $(CXX) $(CXXFLAGS) -DMETRICS_HISTORY=0 -fsyntax-only unit_series_only.cpp 2>/dev/null; then echo "FAIL zero_history_is_rejected: it compiled"; else echo "PASS zero_history_is_rejected"; fi
	@./out/test_hidden; a=$$?; ./out/test_other; b=$$?; exit $$((a + b))

.PHONY: test
