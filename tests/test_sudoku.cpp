#include "board.hpp"
#include "generator.hpp"
#include "solver.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

using sudoku::Board;
using sudoku::Difficulty;
using sudoku::Generator;
using sudoku::Hint;
using sudoku::Solver;
using sudoku::SolveResult;

int g_passed = 0;
int g_failed = 0;

void reportFailure(const char* testName, const char* expr, int line) {
    std::cerr << "[FAIL] " << testName << " (line " << line << "): " << expr << '\n';
}

#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            reportFailure(kTestName, #cond, __LINE__);          \
            ok = false;                                         \
        }                                                       \
    } while (false)

#define RUN_TEST(fn)                                            \
    do {                                                        \
        if (fn()) {                                             \
            ++g_passed;                                         \
            std::cout << "[PASS] " << #fn << '\n';              \
        } else {                                                \
            ++g_failed;                                         \
        }                                                       \
    } while (false)

constexpr std::string_view kEasyPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
constexpr std::string_view kEasyDots =
    "53..7....6..195....98....6.8...6...34..8.3..17...2...6.6....28....419..5....8..79";
constexpr std::string_view kHardPuzzle =
    "000000907000420180000705026100904000050000040000507009920108000034059000507000000";
constexpr std::string_view kArtoInkala2012 =
    "800000000003600000070090200050007000000045700000100030001000068008500010090000400";

bool matchesGivens(const Board& puzzle, const Board& solution) {
    for (int r = 0; r < Board::kSize; ++r) {
        for (int c = 0; c < Board::kSize; ++c) {
            const uint8_t given = puzzle.get(r, c);
            if (given != 0 && solution.get(r, c) != given) {
                return false;
            }
        }
    }
    return true;
}

bool testBoardParsingAndFormatting() {
    constexpr const char* kTestName = "testBoardParsingAndFormatting";
    bool ok = true;

    std::string err;
    const auto b1 = Board::fromString(kEasyPuzzle, &err);
    const auto b2 = Board::fromString(kEasyDots, &err);
    CHECK(b1.has_value());
    CHECK(b2.has_value());
    if (b1 && b2) {
        CHECK(*b1 == *b2);
        CHECK(b1->clueCount() == 30);
        CHECK(b1->emptyCount() == 51);
        CHECK(b1->toString('.') == kEasyDots);
        CHECK(b1->toString('0') == kEasyPuzzle);
        CHECK(b1->isValid());
        CHECK(!b1->isComplete());

        // Round-trip both ASCII and Unicode pretty-printed formats.
        const auto fromAscii = Board::fromString(b1->toPrettyString(false, false), &err);
        const auto fromUnicode = Board::fromString(b1->toPrettyString(true, false), &err);
        CHECK(fromAscii.has_value() && *fromAscii == *b1);
        CHECK(fromUnicode.has_value() && *fromUnicode == *b1);
    }

    // Multi-line file parsing with comment line and separators.
    const std::string tempPath = "tmp_test_sudoku_board.txt";
    {
        std::ofstream out(tempPath);
        out << "# Sample board\n"
            << "5 3 . | . 7 . | . . .\n"
            << "6 . . | 1 9 5 | . . .\n"
            << ". 9 8 | . . . | . 6 .\n"
            << "------+-------+------\n"
            << "8 . . | . 6 . | . . 3\n"
            << "4 . . | 8 . 3 | . . 1\n"
            << "7 . . | . 2 . | . . 6\n"
            << "------+-------+------\n"
            << ". 6 . | . . . | 2 8 .\n"
            << ". . . | 4 1 9 | . . 5\n"
            << ". . . | . 8 . | . 7 9\n";
    }
    const auto fromFile = Board::fromFile(tempPath, &err);
    std::remove(tempPath.c_str());
    CHECK(fromFile.has_value());
    if (fromFile && b1) {
        CHECK(*fromFile == *b1);
    }

    // Invalid inputs.
    CHECK(!Board::fromString("123", &err).has_value());
    CHECK(!err.empty());
    CHECK(!Board::fromString(std::string(81, 'x'), &err).has_value());
    // Duplicate '5' in row 1.
    std::string dupRow(81, '0');
    dupRow[0] = '5';
    dupRow[1] = '5';
    CHECK(!Board::fromString(dupRow, &err).has_value());
    // Duplicate '7' in column 1.
    std::string dupCol(81, '0');
    dupCol[0] = '7';
    dupCol[9] = '7';
    CHECK(!Board::fromString(dupCol, &err).has_value());
    // Duplicate '9' in box 1.
    std::string dupBox(81, '0');
    dupBox[0] = '9';
    dupBox[10] = '9';
    CHECK(!Board::fromString(dupBox, &err).has_value());
    // Missing file.
    CHECK(!Board::fromFile("definitely_missing_sudoku_file.txt", &err).has_value());
    return ok;
}

bool testBoardMasksAndMutation() {
    constexpr const char* kTestName = "testBoardMasksAndMutation";
    bool ok = true;

    Board b;
    CHECK(b.emptyCount() == 81);
    CHECK(b.set(0, 0, 5));
    CHECK(b.get(0, 0) == 5);
    CHECK(!b.set(0, 3, 5)); // row conflict
    CHECK(!b.set(4, 0, 5)); // col conflict
    CHECK(!b.set(2, 2, 5)); // box conflict
    CHECK(!b.canPlace(0, 1, 5));
    CHECK(b.canPlace(0, 1, 6));
    CHECK(b.set(0, 0, 6)); // safe overwrite of existing cell
    CHECK(b.get(0, 0) == 6);
    CHECK(b.canPlace(0, 1, 5)); // 5 is now legal again
    CHECK(!b.canPlace(0, 1, 6));
    CHECK(b.clear(0, 0));
    CHECK(b.emptyCount() == 81);
    CHECK(b.isValid());
    CHECK(!b.set(9, 0, 1));
    CHECK(!b.set(0, 0, 10));
    CHECK(std::popcount(b.candidates(4, 4)) == 9);
    CHECK(b.candidateList(4, 4).size() == 9);
    return ok;
}

bool testSolveClassicAndArtoInkala() {
    constexpr const char* kTestName = "testSolveClassicAndArtoInkala";
    bool ok = true;

    const std::array<std::string_view, 3> puzzles{kEasyPuzzle, kHardPuzzle, kArtoInkala2012};
    for (std::string_view text : puzzles) {
        const auto board = Board::fromString(text);
        CHECK(board.has_value());
        if (!board) {
            continue;
        }
        const SolveResult res = Solver::solve(*board);
        CHECK(res.solved);
        CHECK(res.solution.isComplete());
        CHECK(matchesGivens(*board, res.solution));
        CHECK(res.stats.nodes > 0);
        CHECK(res.stats.elapsedUs >= 0);
        CHECK(Solver::countSolutions(*board, 2) == 1);

        // Re-solving an already solved board works cleanly.
        const SolveResult already = Solver::solve(res.solution);
        CHECK(already.solved);
        CHECK(already.solution == res.solution);
        CHECK(Solver::countSolutions(res.solution, 2) == 1);
    }
    return ok;
}

bool testUnsolvableAndMultiSolution() {
    constexpr const char* kTestName = "testUnsolvableAndMultiSolution";
    bool ok = true;

    // Empty grid has astronomically many solutions; countSolutions must cap at limit.
    Board empty;
    CHECK(Solver::countSolutions(empty, 2) == 2);
    CHECK(Solver::countSolutions(empty, 5) == 5);
    CHECK(Solver::countSolutions(empty, 0) == 0);
    const SolveResult emptySolved = Solver::solve(empty);
    CHECK(emptySolved.solved && emptySolved.solution.isComplete());

    // Valid board state with no legal digit for cell (0, 8) -> unsolvable.
    Board unsolvable;
    // Place 1..8 across row 0 (cols 0..7) and place 9 in col 8 (row 1).
    for (int c = 0; c < 8; ++c) {
        CHECK(unsolvable.set(0, c, c + 1));
    }
    CHECK(unsolvable.set(1, 8, 9));
    CHECK(unsolvable.isValid());
    CHECK(!Solver::solve(unsolvable).solved);
    CHECK(Solver::countSolutions(unsolvable, 2) == 0);

    // Classic easy puzzle minus a few cells -> multiple solutions.
    auto multi = Board::fromString(kEasyPuzzle);
    CHECK(multi.has_value());
    if (multi) {
        // Removing enough clues guarantees >1 solution.
        for (int r = 0; r < 6; ++r) {
            for (int c = 0; c < 9; ++c) {
                multi->clear(r, c);
            }
        }
        CHECK(Solver::countSolutions(*multi, 2) == 2);
    }
    return ok;
}

bool testHintEngine() {
    constexpr const char* kTestName = "testHintEngine";
    bool ok = true;

    // 1. Naked single: row 0 filled except (0, 8), missing digit 9.
    Board naked;
    for (int c = 0; c < 8; ++c) {
        CHECK(naked.set(0, c, c + 1));
    }
    const Hint nakedHint = Solver::nextHint(naked);
    CHECK(nakedHint.available);
    CHECK(nakedHint.strategy == "Naked Single");
    CHECK(nakedHint.row == 0 && nakedHint.col == 8 && nakedHint.digit == 9);
    CHECK(!nakedHint.reason.empty());

    // 2. Hidden single (no naked singles available): force digit 9 in box 0 to only (0, 0).
    // Row 1 and Row 2 contain 9 elsewhere; Col 1 and Col 2 contain 9 elsewhere.
    Board hidden;
    CHECK(hidden.set(1, 4, 9)); // eliminates row 1
    CHECK(hidden.set(2, 7, 9)); // eliminates row 2
    CHECK(hidden.set(4, 1, 9)); // eliminates col 1
    CHECK(hidden.set(7, 2, 9)); // eliminates col 2
    const Hint hiddenHint = Solver::nextHint(hidden);
    CHECK(hiddenHint.available);
    CHECK(hiddenHint.strategy == "Hidden Single");
    CHECK(hiddenHint.row == 0 && hiddenHint.col == 0 && hiddenHint.digit == 9);
    CHECK(!hiddenHint.reason.empty());

    // 3. Fallback solver hint on Arto Inkala 2012 (no naked or hidden singles at start).
    const auto hard = Board::fromString(kArtoInkala2012);
    CHECK(hard.has_value());
    if (hard) {
        const Hint fallbackHint = Solver::nextHint(*hard);
        CHECK(fallbackHint.available);
        CHECK(fallbackHint.strategy == "Solver Deduction");
        const SolveResult solved = Solver::solve(*hard);
        CHECK(solved.solved &&
              solved.solution.get(fallbackHint.row, fallbackHint.col) == fallbackHint.digit);
    }

    // 4. Solved board hint.
    if (hard) {
        const SolveResult solved = Solver::solve(*hard);
        const Hint doneHint = Solver::nextHint(solved.solution);
        CHECK(!doneHint.available && doneHint.boardSolved);
    }

    // 5. Dead-end / unsolvable hint.
    Board dead;
    for (int c = 0; c < 8; ++c) {
        CHECK(dead.set(0, c, c + 1));
    }
    CHECK(dead.set(1, 8, 9));
    const Hint deadHint = Solver::nextHint(dead);
    CHECK(!deadHint.available && deadHint.unsolvable);
    return ok;
}

bool testGeneratorDeterminismAndUniqueness() {
    constexpr const char* kTestName = "testGeneratorDeterminismAndUniqueness";
    bool ok = true;

    const std::array<std::tuple<Difficulty, int, int>, 4> specs{{
        {Difficulty::Easy, 40, 44},
        {Difficulty::Medium, 34, 38},
        {Difficulty::Hard, 29, 33},
        {Difficulty::Expert, 22, 30}, // Greedy carving usually hits 24..28; keep small safety margin.
    }};

    for (const auto& [diff, minClues, maxClues] : specs) {
        const uint64_t seed = 424242u + static_cast<uint64_t>(diff);
        const Board p1 = Generator::generate(diff, seed);
        const Board p2 = Generator::generate(diff, seed);
        const Board p3 = Generator::generate(diff, seed + 1);

        CHECK(p1 == p2);
        CHECK(p1 != p3);
        CHECK(p1.isValid());
        CHECK(p1.clueCount() >= minClues && p1.clueCount() <= maxClues);
        CHECK(Solver::countSolutions(p1, 2) == 1);

        const SolveResult res = Solver::solve(p1);
        CHECK(res.solved && res.solution.isComplete());
        CHECK(matchesGivens(p1, res.solution));
    }

    CHECK(sudoku::parseDifficulty("EASY") == Difficulty::Easy);
    CHECK(sudoku::parseDifficulty("medium") == Difficulty::Medium);
    CHECK(sudoku::parseDifficulty("Hard") == Difficulty::Hard);
    CHECK(sudoku::parseDifficulty("expert") == Difficulty::Expert);
    CHECK(!sudoku::parseDifficulty("impossible").has_value());
    return ok;
}

} // namespace

int main() {
    RUN_TEST(testBoardParsingAndFormatting);
    RUN_TEST(testBoardMasksAndMutation);
    RUN_TEST(testSolveClassicAndArtoInkala);
    RUN_TEST(testUnsolvableAndMultiSolution);
    RUN_TEST(testHintEngine);
    RUN_TEST(testGeneratorDeterminismAndUniqueness);

    std::cout << "\nResults: " << g_passed << " passed, " << g_failed << " failed.\n";
    return g_failed == 0 ? 0 : 1;
}
