#pragma once

#include "board.hpp"

#include <cstdint>
#include <random>
#include <string>

namespace sudoku {

struct SolverStats {
    uint64_t nodes = 0;
    uint64_t backtracks = 0;
    int64_t elapsedUs = 0;
};

struct SolveResult {
    bool solved = false;
    Board solution{};
    SolverStats stats{};
};

struct Hint {
    bool available = false;
    bool boardSolved = false;
    bool unsolvable = false;
    int row = -1; // 0-based
    int col = -1; // 0-based
    int digit = 0;
    std::string strategy;
    std::string reason;
};

class Solver {
public:
    static SolveResult solve(const Board& board);
    static SolveResult solveRandomized(const Board& board, std::mt19937_64& rng);
    static int countSolutions(const Board& board, int limit = 2);
    static Hint nextHint(const Board& board);
};

} // namespace sudoku
