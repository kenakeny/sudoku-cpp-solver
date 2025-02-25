CXX := g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Iinclude

CORE_SRCS := src/board.cpp src/solver.cpp src/generator.cpp
CORE_OBJS := $(CORE_SRCS:.cpp=.o)
HEADERS := include/board.hpp include/solver.hpp include/generator.hpp

MAIN_OBJ := src/main.o
TEST_OBJ := tests/test_sudoku.o

APP := sudoku.exe
TEST_BIN := test_sudoku.exe

.PHONY: all test clean

all: $(APP) $(TEST_BIN)

$(APP): $(CORE_OBJS) $(MAIN_OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(TEST_BIN): $(CORE_OBJS) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

src/%.o: src/%.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

tests/%.o: tests/%.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(CORE_OBJS) $(MAIN_OBJ) $(TEST_OBJ) $(APP) $(TEST_BIN)
