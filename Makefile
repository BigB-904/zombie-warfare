# make             build the game
# make run         build and play
# make test        build and run the unit tests (no window needed)
# make screenshot  regenerate docs/screenshot.png
# make clean       remove build output
#
# Needs SFML 2.6 or SFML 3 (Ubuntu/Debian: sudo apt install libsfml-dev)

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -pedantic -O2
SFML     := -lsfml-graphics -lsfml-window -lsfml-system

GAME    := zombie-warfare
HEADERS := $(wildcard src/*.h)

.PHONY: all run test screenshot clean

all: $(GAME)

$(GAME): src/main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) src/main.cpp -o $@ $(SFML)

tests/run_tests: tests/tests.cpp src/Board.h src/AVL.h src/Storage.h
	$(CXX) $(CXXFLAGS) -Isrc tests/tests.cpp -o $@

run: $(GAME)
	./$(GAME)

test: tests/run_tests
	./tests/run_tests

screenshot: $(GAME)
	./$(GAME) --screenshot docs/screenshot.png

clean:
	rm -f $(GAME) $(GAME).exe tests/run_tests tests/run_tests.exe
