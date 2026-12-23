# SudokuCpp Solver

A fast, zero-dependency C++20 Sudoku solver, unique-solution puzzle generator, hint engine, and interactive CLI game.

## Preview

![SudokuCpp Solver CLI Demo](docs/screenshots/cli-demo.png)

## Features

- **Bitmask Board Engine** (`include/board.hpp`, `src/board.cpp`): 9x9 board tracking row, column, and 3x3 box constraints with `uint16_t[9]` bitmasks, strict validation, parsing from 81-char strings (`0` or `.`) or multi-line files, candidate lookup, and Unicode/ASCII box-drawing pretty-printing.
- **Fast Solver & Hint Engine** (`include/solver.hpp`, `src/solver.cpp`):
  - Backtracking with **MRV (Minimum Remaining Values)** heuristic and **naked-single constraint propagation** using trail undo.
  - `countSolutions(board, limit)` for uniqueness checking (`limit = 2`).
  - Step-by-step `nextHint(board)` explaining **Naked Single**, **Hidden Single**, or fallback **Solver Deduction** moves.
  - Tracks nodes visited, backtracks, and elapsed microseconds.
- **Seeded Unique-Solution Generator** (`include/generator.hpp`, `src/generator.cpp`): Supports `easy`, `medium`, `hard`, and `expert` levels with deterministic seeding and guaranteed single-solution puzzles.
- **CLI** (`src/main.cpp`): `solve`, `generate`, `play` (interactive REPL with `hint`, `undo`, `check`, `solve`), `bench` (including Arto Inkala's 2012 puzzle), and `--help`.

## Project Layout

```text
include/
  board.hpp
  solver.hpp
  generator.hpp
src/
  board.cpp
  solver.cpp
  generator.cpp
  main.cpp
tests/
  test_sudoku.cpp
Makefile
README.md
```

## Build & Test

Requires a C++20 compiler (tested with MSYS2 `g++ 14.2.0`, standard library only).

```bash
# Build both sudoku.exe and test_sudoku.exe
mingw32-make all

# Build and run the test suite
mingw32-make test

# Remove build artifacts
mingw32-make clean
```

Or compile directly with `g++`:

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Iinclude src/board.cpp src/solver.cpp src/generator.cpp src/main.cpp -o sudoku.exe
g++ -std=c++20 -O2 -Wall -Wextra -Iinclude src/board.cpp src/solver.cpp src/generator.cpp tests/test_sudoku.cpp -o test_sudoku.exe
```

## CLI Examples

```bash
# Show help
./sudoku.exe --help

# Solve from an 81-char string (use --ascii for ASCII box borders)
./sudoku.exe solve 800000000003600000070090200050007000000045700000100030001000068008500010090000400

# Solve from a multi-line file
./sudoku.exe solve --file puzzle.txt

# Generate a reproducible puzzle
./sudoku.exe generate --difficulty hard --seed 42

# Play interactively
./sudoku.exe play --difficulty medium --seed 7

# Run benchmark (4 built-in puzzles including Arto Inkala 2012 + N generated puzzles)
./sudoku.exe bench --count 5
```

## License

Licensed under the [MIT + NO CLAUDE License (MITNC-1.0)](LICENSE).
