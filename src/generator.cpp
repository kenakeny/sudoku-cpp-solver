#include "generator.hpp"

#include "solver.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <numeric>
#include <random>
#include <string>

namespace sudoku {

namespace {

struct ClueRange {
    int minClues;
    int maxClues;
};

ClueRange clueRangeFor(Difficulty difficulty) noexcept {
    switch (difficulty) {
    case Difficulty::Easy:
        return {40, 44};
    case Difficulty::Medium:
        return {34, 38};
    case Difficulty::Hard:
        return {29, 33};
    case Difficulty::Expert:
        return {24, 28};
    }
    return {34, 38};
}

Board generateSolvedBoard(std::mt19937_64& rng) {
    Board board;
    std::array<int, Board::kSize> digits{1, 2, 3, 4, 5, 6, 7, 8, 9};

    // Diagonal 3x3 boxes share no rows or columns, so they can be filled independently.
    for (int box = 0; box < 3; ++box) {
        std::shuffle(digits.begin(), digits.end(), rng);
        const int base = box * 3;
        int k = 0;
        for (int dr = 0; dr < 3; ++dr) {
            for (int dc = 0; dc < 3; ++dc) {
                const int digit = digits[k++];
                board.placeUnchecked(base + dr, base + dc, digit, Board::digitBit(digit));
            }
        }
    }

    const SolveResult solved = Solver::solveRandomized(board, rng);
    return solved.solution;
}

Board carveUniquePuzzle(const Board& solved, int targetClues, std::mt19937_64& rng) {
    Board puzzle = solved;
    std::array<int, Board::kCells> order{};
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), rng);

    for (int idx : order) {
        if (puzzle.clueCount() <= targetClues) {
            break;
        }
        const int row = idx / Board::kSize;
        const int col = idx % Board::kSize;
        const int backup = puzzle.getUnchecked(idx);
        puzzle.removeUnchecked(row, col, Board::digitBit(backup));

        if (Solver::countSolutions(puzzle, 2) != 1) {
            puzzle.placeUnchecked(row, col, backup, Board::digitBit(backup));
        }
    }

    return puzzle;
}

} // namespace

std::string_view difficultyToString(Difficulty difficulty) noexcept {
    switch (difficulty) {
    case Difficulty::Easy:
        return "easy";
    case Difficulty::Medium:
        return "medium";
    case Difficulty::Hard:
        return "hard";
    case Difficulty::Expert:
        return "expert";
    }
    return "medium";
}

std::optional<Difficulty> parseDifficulty(std::string_view text) noexcept {
    std::string lower;
    lower.reserve(text.size());
    for (unsigned char ch : text) {
        lower.push_back(static_cast<char>(std::tolower(ch)));
    }

    if (lower == "easy") {
        return Difficulty::Easy;
    }
    if (lower == "medium" || lower == "med") {
        return Difficulty::Medium;
    }
    if (lower == "hard") {
        return Difficulty::Hard;
    }
    if (lower == "expert") {
        return Difficulty::Expert;
    }
    return std::nullopt;
}

uint64_t Generator::randomSeed() {
    std::random_device rd;
    const uint64_t hi = static_cast<uint64_t>(rd());
    const uint64_t lo = static_cast<uint64_t>(rd());
    return (hi << 32) ^ lo;
}

Board Generator::generate(Difficulty difficulty, uint64_t seed) {
    std::mt19937_64 rng(seed);
    const ClueRange range = clueRangeFor(difficulty);
    std::uniform_int_distribution<int> targetDist(range.minClues, range.maxClues);
    const int targetClues = targetDist(rng);

    // Retry a bounded number of times if greedy removal stalls above maxClues (mainly for Expert).
    constexpr int kMaxAttempts = 12;
    Board bestPuzzle;
    int bestClues = Board::kCells + 1;

    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        const Board solved = generateSolvedBoard(rng);
        Board candidate = carveUniquePuzzle(solved, targetClues, rng);
        const int clues = candidate.clueCount();

        if (clues < bestClues) {
            bestPuzzle = candidate;
            bestClues = clues;
        }
        if (clues >= range.minClues && clues <= range.maxClues) {
            return candidate;
        }
    }

    return bestPuzzle;
}

Board Generator::generate(Difficulty difficulty) {
    return generate(difficulty, randomSeed());
}

} // namespace sudoku
