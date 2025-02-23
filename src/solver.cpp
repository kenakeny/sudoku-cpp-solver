#include "solver.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <sstream>

namespace sudoku {

namespace {

using Clock = std::chrono::steady_clock;
using Trail = std::array<int, Board::kCells>;

void undoTrail(Board& board, const Trail& trail, int& trailLen, int savedLen) noexcept {
    while (trailLen > savedLen) {
        const int idx = trail[--trailLen];
        const int r = idx / Board::kSize;
        const int c = idx % Board::kSize;
        board.removeUnchecked(r, c, Board::digitBit(board.getUnchecked(idx)));
    }
}

// Propagates naked singles to a fixpoint. Returns false if any empty cell reaches zero candidates.
bool propagateNakedSingles(Board& board, Trail& trail, int& trailLen) noexcept {
    bool progress = true;
    while (progress) {
        progress = false;
        for (int r = 0; r < Board::kSize; ++r) {
            for (int c = 0; c < Board::kSize; ++c) {
                const int idx = Board::cellIndex(r, c);
                if (board.getUnchecked(idx) != 0) {
                    continue;
                }
                const uint16_t cand = board.candidatesUnchecked(r, c);
                if (cand == 0) {
                    return false;
                }
                if (std::popcount(cand) == 1) {
                    const int digit = std::countr_zero(cand) + 1;
                    board.placeUnchecked(r, c, digit, cand);
                    trail[trailLen++] = idx;
                    progress = true;
                }
            }
        }
    }
    return true;
}

struct MrvChoice {
    int row = -1;
    int col = -1;
    uint16_t candidates = 0;
    int count = Board::kSize + 1;
};

MrvChoice selectMrvCell(const Board& board) noexcept {
    MrvChoice best;
    for (int r = 0; r < Board::kSize; ++r) {
        for (int c = 0; c < Board::kSize; ++c) {
            if (board.getUnchecked(Board::cellIndex(r, c)) != 0) {
                continue;
            }
            const uint16_t cand = board.candidatesUnchecked(r, c);
            const int count = std::popcount(cand);
            if (count < best.count) {
                best = {r, c, cand, count};
                if (count <= 2) {
                    // Propagation already handled 0 and 1, so 2 is minimal.
                    return best;
                }
            }
        }
    }
    return best;
}

bool solveRecursive(Board& board, Trail& trail, int& trailLen, SolverStats& stats, std::mt19937_64* rng) {
    ++stats.nodes;
    const int savedLen = trailLen;

    if (!propagateNakedSingles(board, trail, trailLen)) {
        undoTrail(board, trail, trailLen, savedLen);
        return false;
    }

    if (board.emptyCount() == 0) {
        return true;
    }

    const MrvChoice mrv = selectMrvCell(board);
    std::array<int, Board::kSize> digits{};
    int digitCount = 0;
    uint16_t mask = mrv.candidates;
    while (mask != 0) {
        const int bitIdx = std::countr_zero(mask);
        digits[digitCount++] = bitIdx + 1;
        mask &= static_cast<uint16_t>(mask - 1);
    }

    if (rng != nullptr) {
        std::shuffle(digits.begin(), digits.begin() + digitCount, *rng);
    }

    const int branchIdx = Board::cellIndex(mrv.row, mrv.col);
    for (int i = 0; i < digitCount; ++i) {
        const int digit = digits[i];
        const int branchSaved = trailLen;
        board.placeUnchecked(mrv.row, mrv.col, digit, Board::digitBit(digit));
        trail[trailLen++] = branchIdx;

        if (solveRecursive(board, trail, trailLen, stats, rng)) {
            return true;
        }

        undoTrail(board, trail, trailLen, branchSaved);
        ++stats.backtracks;
    }

    undoTrail(board, trail, trailLen, savedLen);
    return false;
}

void countRecursive(Board& board, Trail& trail, int& trailLen, int limit, int& found) noexcept {
    if (found >= limit) {
        return;
    }
    const int savedLen = trailLen;

    if (!propagateNakedSingles(board, trail, trailLen)) {
        undoTrail(board, trail, trailLen, savedLen);
        return;
    }

    if (board.emptyCount() == 0) {
        ++found;
        undoTrail(board, trail, trailLen, savedLen);
        return;
    }

    const MrvChoice mrv = selectMrvCell(board);
    uint16_t mask = mrv.candidates;
    const int branchIdx = Board::cellIndex(mrv.row, mrv.col);

    while (mask != 0 && found < limit) {
        const int bitIdx = std::countr_zero(mask);
        const uint16_t bit = static_cast<uint16_t>(1u << bitIdx);
        mask &= static_cast<uint16_t>(mask - 1);

        const int branchSaved = trailLen;
        board.placeUnchecked(mrv.row, mrv.col, bitIdx + 1, bit);
        trail[trailLen++] = branchIdx;

        countRecursive(board, trail, trailLen, limit, found);

        undoTrail(board, trail, trailLen, branchSaved);
    }

    undoTrail(board, trail, trailLen, savedLen);
}

std::string formatCandidates(uint16_t mask) {
    std::ostringstream oss;
    oss << '{';
    bool first = true;
    while (mask != 0) {
        if (!first) {
            oss << ", ";
        }
        const int bitIdx = std::countr_zero(mask);
        oss << (bitIdx + 1);
        mask &= static_cast<uint16_t>(mask - 1);
        first = false;
    }
    oss << '}';
    return oss.str();
}

SolveResult runSolve(const Board& board, std::mt19937_64* rng) {
    const auto start = Clock::now();
    SolveResult result;
    result.solution = board;

    if (!board.isValid()) {
        result.stats.elapsedUs =
            std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
        return result;
    }

    Trail trail{};
    int trailLen = 0;
    result.solved = solveRecursive(result.solution, trail, trailLen, result.stats, rng);
    result.stats.elapsedUs =
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
    return result;
}

} // namespace

SolveResult Solver::solve(const Board& board) {
    return runSolve(board, nullptr);
}

SolveResult Solver::solveRandomized(const Board& board, std::mt19937_64& rng) {
    return runSolve(board, &rng);
}

int Solver::countSolutions(const Board& board, int limit) {
    if (limit <= 0 || !board.isValid()) {
        return 0;
    }
    Board copy = board;
    Trail trail{};
    int trailLen = 0;
    int found = 0;
    countRecursive(copy, trail, trailLen, limit, found);
    return found;
}

Hint Solver::nextHint(const Board& board) {
    if (!board.isValid()) {
        return Hint{false, false, true, -1, -1, 0, "Invalid Board",
                    "Current board contains conflicting digits."};
    }
    if (board.isComplete()) {
        return Hint{false, true, false, -1, -1, 0, "Solved",
                    "Board is already completely solved."};
    }

    // Check for immediate dead ends before recommending any single.
    for (int r = 0; r < Board::kSize; ++r) {
        for (int c = 0; c < Board::kSize; ++c) {
            if (board.getUnchecked(Board::cellIndex(r, c)) == 0 &&
                board.candidatesUnchecked(r, c) == 0) {
                return Hint{false, false, true, r, c, 0, "Dead End",
                            "Row " + std::to_string(r + 1) + ", Col " + std::to_string(c + 1) +
                                " has no valid candidates left."};
            }
        }
    }

    // 1. Naked Single: an empty cell with exactly one candidate digit.
    for (int r = 0; r < Board::kSize; ++r) {
        for (int c = 0; c < Board::kSize; ++c) {
            if (board.getUnchecked(Board::cellIndex(r, c)) != 0) {
                continue;
            }
            const uint16_t cand = board.candidatesUnchecked(r, c);
            if (std::popcount(cand) == 1) {
                const int digit = std::countr_zero(cand) + 1;
                return Hint{true, false, false, r, c, digit, "Naked Single",
                            "Row " + std::to_string(r + 1) + ", Col " + std::to_string(c + 1) +
                                " has only one legal candidate (" + std::to_string(digit) +
                                "); all other digits are eliminated by its row, column, or 3x3 box."};
            }
        }
    }

    // 2. Hidden Single in rows.
    for (int r = 0; r < Board::kSize; ++r) {
        for (int d = 1; d <= Board::kSize; ++d) {
            const uint16_t bit = Board::digitBit(d);
            if ((board.rowMask(r) & bit) != 0) {
                continue;
            }
            int count = 0;
            int onlyCol = -1;
            for (int c = 0; c < Board::kSize; ++c) {
                if (board.getUnchecked(Board::cellIndex(r, c)) == 0 &&
                    (board.candidatesUnchecked(r, c) & bit) != 0) {
                    ++count;
                    onlyCol = c;
                    if (count > 1) {
                        break;
                    }
                }
            }
            if (count == 1) {
                return Hint{true, false, false, r, onlyCol, d, "Hidden Single",
                            "In row " + std::to_string(r + 1) + ", digit " + std::to_string(d) +
                                " can only go in Col " + std::to_string(onlyCol + 1) + "."};
            }
        }
    }

    // 3. Hidden Single in columns.
    for (int c = 0; c < Board::kSize; ++c) {
        for (int d = 1; d <= Board::kSize; ++d) {
            const uint16_t bit = Board::digitBit(d);
            if ((board.colMask(c) & bit) != 0) {
                continue;
            }
            int count = 0;
            int onlyRow = -1;
            for (int r = 0; r < Board::kSize; ++r) {
                if (board.getUnchecked(Board::cellIndex(r, c)) == 0 &&
                    (board.candidatesUnchecked(r, c) & bit) != 0) {
                    ++count;
                    onlyRow = r;
                    if (count > 1) {
                        break;
                    }
                }
            }
            if (count == 1) {
                return Hint{true, false, false, onlyRow, c, d, "Hidden Single",
                            "In column " + std::to_string(c + 1) + ", digit " + std::to_string(d) +
                                " can only go in Row " + std::to_string(onlyRow + 1) + "."};
            }
        }
    }

    // 4. Hidden Single in 3x3 boxes.
    for (int b = 0; b < Board::kSize; ++b) {
        const int br = (b / 3) * 3;
        const int bc = (b % 3) * 3;
        for (int d = 1; d <= Board::kSize; ++d) {
            const uint16_t bit = Board::digitBit(d);
            if ((board.boxMask(b) & bit) != 0) {
                continue;
            }
            int count = 0;
            int onlyR = -1;
            int onlyC = -1;
            for (int dr = 0; dr < 3 && count <= 1; ++dr) {
                for (int dc = 0; dc < 3; ++dc) {
                    const int r = br + dr;
                    const int c = bc + dc;
                    if (board.getUnchecked(Board::cellIndex(r, c)) == 0 &&
                        (board.candidatesUnchecked(r, c) & bit) != 0) {
                        ++count;
                        onlyR = r;
                        onlyC = c;
                        if (count > 1) {
                            break;
                        }
                    }
                }
            }
            if (count == 1) {
                return Hint{true, false, false, onlyR, onlyC, d, "Hidden Single",
                            "In 3x3 box " + std::to_string(b + 1) + ", digit " + std::to_string(d) +
                                " can only go in Row " + std::to_string(onlyR + 1) +
                                ", Col " + std::to_string(onlyC + 1) + "."};
            }
        }
    }

    // 5. Fallback: use the solver to deduce the most constrained cell (MRV).
    const SolveResult solved = solve(board);
    if (!solved.solved) {
        return Hint{false, false, true, -1, -1, 0, "Unsolvable",
                    "No valid solution exists from the current board state."};
    }

    const MrvChoice mrv = selectMrvCell(board);
    const int digit = solved.solution.get(mrv.row, mrv.col);
    return Hint{true, false, false, mrv.row, mrv.col, digit, "Solver Deduction",
                "No naked or hidden single is available; backtracking from the most constrained cell (Row " +
                    std::to_string(mrv.row + 1) + ", Col " + std::to_string(mrv.col + 1) +
                    ", candidates " + formatCandidates(mrv.candidates) +
                    ") yields digit " + std::to_string(digit) + "."};
}

} // namespace sudoku
