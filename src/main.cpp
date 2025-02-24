#include "board.hpp"
#include "generator.hpp"
#include "solver.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

using sudoku::Board;
using sudoku::Difficulty;
using sudoku::Generator;
using sudoku::Hint;
using sudoku::Solver;
using sudoku::SolveResult;

constexpr std::string_view kEasyPuzzle =
    "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
constexpr std::string_view kMediumPuzzle =
    "009748000700000000020109000007000240064010590098000300000803020000000006000275900";
constexpr std::string_view kHardPuzzle =
    "000000907000420180000705026100904000050000040000507009920108000034059000507000000";
constexpr std::string_view kArtoInkala2012 =
    "800000000003600000070090200050007000000045700000100030001000068008500010090000400";

std::optional<uint64_t> parseUint64(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }
    uint64_t value = 0;
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        return std::nullopt;
    }
    return value;
}

std::optional<int> parseIntInRange(std::string_view text, int lo, int hi) {
    if (text.empty()) {
        return std::nullopt;
    }
    int value = 0;
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end || value < lo || value > hi) {
        return std::nullopt;
    }
    return value;
}

void printUsage() {
    std::cout
        << "SudokuCpp Solver - Fast C++20 Sudoku solver, generator, and CLI game\n\n"
        << "Usage:\n"
        << "  sudoku solve <81-char-puzzle | --file path> [--ascii]\n"
        << "  sudoku generate [--difficulty easy|medium|hard|expert] [--seed N] [--ascii]\n"
        << "  sudoku play [--difficulty easy|medium|hard|expert] [--seed N] [--ascii]\n"
        << "  sudoku bench [--count N]\n"
        << "  sudoku --help\n\n"
        << "Interactive commands (inside 'play'):\n"
        << "  set r c v   Place digit v (1-9) at row r, col c (1-9)\n"
        << "  clear r c   Clear a non-given cell\n"
        << "  hint        Show the next logical move with explanation\n"
        << "  undo        Undo the last move\n"
        << "  check       Verify current entries against the unique solution\n"
        << "  solve       Reveal the full solution\n"
        << "  show        Reprint the board\n"
        << "  help        List commands\n"
        << "  quit        Exit the game\n";
}

bool parseDifficultyAndSeedArgs(int argc, char* argv[], int startIdx,
                                Difficulty& difficulty,
                                std::optional<uint64_t>& seed,
                                bool& unicode) {
    for (int i = startIdx; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--difficulty" || arg == "-d") {
            if (i + 1 >= argc) {
                std::cerr << "Error: Missing value for " << arg << ".\n";
                return false;
            }
            const auto parsed = sudoku::parseDifficulty(argv[++i]);
            if (!parsed) {
                std::cerr << "Error: Invalid difficulty '" << argv[i]
                          << "' (expected easy|medium|hard|expert).\n";
                return false;
            }
            difficulty = *parsed;
        } else if (arg == "--seed" || arg == "-s") {
            if (i + 1 >= argc) {
                std::cerr << "Error: Missing value for " << arg << ".\n";
                return false;
            }
            const auto parsed = parseUint64(argv[++i]);
            if (!parsed) {
                std::cerr << "Error: Invalid seed '" << argv[i]
                          << "' (expected non-negative integer).\n";
                return false;
            }
            seed = *parsed;
        } else if (arg == "--ascii") {
            unicode = false;
        } else {
            std::cerr << "Error: Unknown option '" << arg << "'.\n";
            return false;
        }
    }
    return true;
}

int cmdSolve(int argc, char* argv[]) {
    bool unicode = true;
    std::optional<std::string> puzzleStr;
    std::optional<std::string> filePath;

    for (int i = 2; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--ascii") {
            unicode = false;
        } else if (arg == "--file" || arg == "-f") {
            if (i + 1 >= argc) {
                std::cerr << "Error: Missing path after " << arg << ".\n";
                return 1;
            }
            if (filePath || puzzleStr) {
                std::cerr << "Error: Specify only one puzzle string or --file path.\n";
                return 1;
            }
            filePath = argv[++i];
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "Error: Unknown option '" << arg << "'.\n";
            return 1;
        } else {
            if (filePath || puzzleStr) {
                std::cerr << "Error: Unexpected extra argument '" << arg << "'.\n";
                return 1;
            }
            puzzleStr = std::string(arg);
        }
    }

    if (!puzzleStr && !filePath) {
        std::cerr << "Error: Provide an 81-char puzzle string or --file <path>.\n";
        return 1;
    }

    std::string error;
    const std::optional<Board> parsed =
        filePath ? Board::fromFile(*filePath, &error) : Board::fromString(*puzzleStr, &error);
    if (!parsed) {
        std::cerr << "Error: " << error << '\n';
        return 1;
    }

    std::cout << "Input puzzle (" << parsed->clueCount() << " clues):\n";
    parsed->prettyPrint(std::cout, unicode, true);

    const SolveResult result = Solver::solve(*parsed);
    if (!result.solved) {
        std::cout << "\nNo solution exists.\n";
        std::cout << "Stats: nodes=" << result.stats.nodes
                  << ", backtracks=" << result.stats.backtracks
                  << ", time=" << result.stats.elapsedUs << " us\n";
        return 1;
    }

    std::cout << "\nSolution:\n";
    result.solution.prettyPrint(std::cout, unicode, true);
    std::cout << "String: " << result.solution.toString() << '\n';
    std::cout << "Stats: nodes=" << result.stats.nodes
              << ", backtracks=" << result.stats.backtracks
              << ", time=" << result.stats.elapsedUs << " us\n";
    return 0;
}

int cmdGenerate(int argc, char* argv[]) {
    Difficulty difficulty = Difficulty::Medium;
    std::optional<uint64_t> seed;
    bool unicode = true;

    if (!parseDifficultyAndSeedArgs(argc, argv, 2, difficulty, seed, unicode)) {
        return 1;
    }

    const uint64_t actualSeed = seed.value_or(Generator::randomSeed());
    const Board puzzle = Generator::generate(difficulty, actualSeed);
    const int solutions = Solver::countSolutions(puzzle, 2);

    std::cout << "Generated puzzle (difficulty=" << sudoku::difficultyToString(difficulty)
              << ", seed=" << actualSeed
              << ", clues=" << puzzle.clueCount()
              << ", unique=" << (solutions == 1 ? "yes" : "no") << "):\n";
    puzzle.prettyPrint(std::cout, unicode, true);
    std::cout << "String: " << puzzle.toString() << '\n';
    return solutions == 1 ? 0 : 1;
}

void printPlayHelp() {
    std::cout << "Commands: set r c v | clear r c | hint | undo | check | solve | show | help | quit\n";
}

int cmdPlay(int argc, char* argv[]) {
    Difficulty difficulty = Difficulty::Medium;
    std::optional<uint64_t> seed;
    bool unicode = true;

    if (!parseDifficultyAndSeedArgs(argc, argv, 2, difficulty, seed, unicode)) {
        return 1;
    }

    const uint64_t actualSeed = seed.value_or(Generator::randomSeed());
    const Board initial = Generator::generate(difficulty, actualSeed);
    const SolveResult solved = Solver::solve(initial);
    if (!solved.solved) {
        std::cerr << "Error: Failed to solve generated puzzle.\n";
        return 1;
    }

    Board current = initial;
    std::vector<Board> history;

    std::cout << "SudokuCpp Play Mode (difficulty=" << sudoku::difficultyToString(difficulty)
              << ", seed=" << actualSeed << ", clues=" << initial.clueCount() << ")\n";
    printPlayHelp();
    current.prettyPrint(std::cout, unicode, true);

    std::string line;
    while (true) {
        std::cout << "\nsudoku> " << std::flush;
        if (!std::getline(std::cin, line)) {
            std::cout << "\nGoodbye.\n";
            break;
        }

        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            continue;
        }

        if (cmd == "quit" || cmd == "exit") {
            std::cout << "Goodbye.\n";
            break;
        }
        if (cmd == "help") {
            printPlayHelp();
            continue;
        }
        if (cmd == "show" || cmd == "print") {
            current.prettyPrint(std::cout, unicode, true);
            continue;
        }
        if (cmd == "set") {
            std::string rs, cs, vs;
            if (!(iss >> rs >> cs >> vs)) {
                std::cout << "Usage: set <row 1-9> <col 1-9> <digit 1-9>\n";
                continue;
            }
            const auto r = parseIntInRange(rs, 1, 9);
            const auto c = parseIntInRange(cs, 1, 9);
            const auto v = parseIntInRange(vs, 1, 9);
            if (!r || !c || !v) {
                std::cout << "Row, col, and digit must all be integers from 1 to 9.\n";
                continue;
            }
            if (initial.get(*r - 1, *c - 1) != 0) {
                std::cout << "Cell (" << *r << ", " << *c << ") is a fixed clue and cannot be modified.\n";
                continue;
            }
            Board next = current;
            if (!next.set(*r - 1, *c - 1, *v)) {
                std::cout << "Conflict: digit " << *v << " cannot be placed at (" << *r << ", " << *c << ").\n";
                continue;
            }
            history.push_back(current);
            current = next;
            current.prettyPrint(std::cout, unicode, true);
            if (current.isComplete()) {
                std::cout << "Congratulations! You solved the puzzle.\n";
            }
            continue;
        }
        if (cmd == "clear") {
            std::string rs, cs;
            if (!(iss >> rs >> cs)) {
                std::cout << "Usage: clear <row 1-9> <col 1-9>\n";
                continue;
            }
            const auto r = parseIntInRange(rs, 1, 9);
            const auto c = parseIntInRange(cs, 1, 9);
            if (!r || !c) {
                std::cout << "Row and col must be integers from 1 to 9.\n";
                continue;
            }
            if (initial.get(*r - 1, *c - 1) != 0) {
                std::cout << "Cell (" << *r << ", " << *c << ") is a fixed clue and cannot be cleared.\n";
                continue;
            }
            if (current.get(*r - 1, *c - 1) == 0) {
                std::cout << "Cell (" << *r << ", " << *c << ") is already empty.\n";
                continue;
            }
            history.push_back(current);
            current.clear(*r - 1, *c - 1);
            current.prettyPrint(std::cout, unicode, true);
            continue;
        }
        if (cmd == "undo") {
            if (history.empty()) {
                std::cout << "Nothing to undo.\n";
                continue;
            }
            current = history.back();
            history.pop_back();
            current.prettyPrint(std::cout, unicode, true);
            continue;
        }
        if (cmd == "hint") {
            const Hint hint = Solver::nextHint(current);
            if (hint.boardSolved) {
                std::cout << "[Solved] " << hint.reason << '\n';
            } else if (hint.unsolvable || !hint.available) {
                std::cout << "[" << hint.strategy << "] " << hint.reason << '\n';
            } else {
                std::cout << "[" << hint.strategy << "] Place " << hint.digit
                          << " at (" << (hint.row + 1) << ", " << (hint.col + 1) << ").\n"
                          << "Reason: " << hint.reason << '\n';
            }
            continue;
        }
        if (cmd == "check") {
            int mismatches = 0;
            for (int r = 0; r < Board::kSize; ++r) {
                for (int c = 0; c < Board::kSize; ++c) {
                    const uint8_t val = current.get(r, c);
                    if (val != 0 && val != solved.solution.get(r, c)) {
                        ++mismatches;
                    }
                }
            }
            if (mismatches == 0) {
                std::cout << "Check passed: all entered digits match the unique solution. "
                          << current.emptyCount() << " cell(s) remaining.\n";
            } else {
                std::cout << "Check found " << mismatches
                          << " incorrect entry/entries compared to the unique solution.\n";
            }
            continue;
        }
        if (cmd == "solve") {
            history.push_back(current);
            current = solved.solution;
            std::cout << "Full solution (use 'undo' to return or 'quit' to exit):\n";
            current.prettyPrint(std::cout, unicode, true);
            continue;
        }

        std::cout << "Unknown command '" << cmd << "'. Type 'help' for commands.\n";
    }
    return 0;
}

int cmdBench(int argc, char* argv[]) {
    int count = 5;
    for (int i = 2; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--count" || arg == "-n") {
            if (i + 1 >= argc) {
                std::cerr << "Error: Missing value for " << arg << ".\n";
                return 1;
            }
            const auto parsed = parseIntInRange(argv[++i], 1, 10000);
            if (!parsed) {
                std::cerr << "Error: Invalid count '" << argv[i] << "' (expected 1..10000).\n";
                return 1;
            }
            count = *parsed;
        } else {
            std::cerr << "Error: Unknown option '" << arg << "'.\n";
            return 1;
        }
    }

    struct BenchCase {
        std::string name;
        Board board;
    };

    std::vector<BenchCase> cases;
    const std::array<std::pair<const char*, std::string_view>, 4> builtins{{
        {"Classic Easy", kEasyPuzzle},
        {"Classic Medium", kMediumPuzzle},
        {"Classic Hard", kHardPuzzle},
        {"Arto Inkala 2012", kArtoInkala2012},
    }};

    for (const auto& [name, str] : builtins) {
        std::string err;
        const auto board = Board::fromString(str, &err);
        if (!board) {
            std::cerr << "Error: Built-in puzzle '" << name << "' failed to parse: " << err << '\n';
            return 1;
        }
        cases.push_back({name, *board});
    }

    const std::array<Difficulty, 4> diffs{
        Difficulty::Easy, Difficulty::Medium, Difficulty::Hard, Difficulty::Expert};
    const auto genStart = std::chrono::steady_clock::now();
    for (int i = 0; i < count; ++i) {
        const Difficulty diff = diffs[static_cast<size_t>(i) % diffs.size()];
        const uint64_t seed = 1000u + static_cast<uint64_t>(i);
        std::string label = "Gen #" + std::to_string(i + 1) + " (" +
                            std::string(sudoku::difficultyToString(diff)) + ")";
        cases.push_back({std::move(label), Generator::generate(diff, seed)});
    }
    const int64_t genMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::steady_clock::now() - genStart)
                              .count();

    std::cout << std::left << std::setw(22) << "Puzzle"
              << std::right << std::setw(7) << "Clues"
              << std::setw(8) << "Status"
              << std::setw(10) << "Nodes"
              << std::setw(12) << "Backtracks"
              << std::setw(12) << "Time (us)" << '\n';
    std::cout << std::string(71, '-') << '\n';

    uint64_t totalNodes = 0;
    uint64_t totalBacktracks = 0;
    int64_t totalUs = 0;
    int64_t maxUs = 0;
    int failures = 0;

    for (const BenchCase& c : cases) {
        const SolveResult res = Solver::solve(c.board);
        const bool ok = res.solved && res.solution.isComplete();
        if (!ok) {
            ++failures;
        }
        totalNodes += res.stats.nodes;
        totalBacktracks += res.stats.backtracks;
        totalUs += res.stats.elapsedUs;
        if (res.stats.elapsedUs > maxUs) {
            maxUs = res.stats.elapsedUs;
        }

        std::cout << std::left << std::setw(22) << c.name
                  << std::right << std::setw(7) << c.board.clueCount()
                  << std::setw(8) << (ok ? "OK" : "FAIL")
                  << std::setw(10) << res.stats.nodes
                  << std::setw(12) << res.stats.backtracks
                  << std::setw(12) << res.stats.elapsedUs << '\n';
    }

    const double avgUs = cases.empty() ? 0.0 : static_cast<double>(totalUs) / static_cast<double>(cases.size());
    std::cout << std::string(71, '-') << '\n';
    std::cout << "Summary: " << (cases.size() - static_cast<size_t>(failures)) << "/" << cases.size()
              << " solved, total_solve=" << totalUs << " us"
              << ", avg=" << std::fixed << std::setprecision(1) << avgUs << " us"
              << ", max=" << maxUs << " us"
              << ", nodes=" << totalNodes
              << ", backtracks=" << totalBacktracks
              << ", gen_time=" << genMs << " ms (" << count << " generated)\n";

    return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 0;
    }

    const std::string_view cmd = argv[1];
    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        printUsage();
        return 0;
    }
    if (cmd == "solve") {
        return cmdSolve(argc, argv);
    }
    if (cmd == "generate") {
        return cmdGenerate(argc, argv);
    }
    if (cmd == "play") {
        return cmdPlay(argc, argv);
    }
    if (cmd == "bench") {
        return cmdBench(argc, argv);
    }

    std::cerr << "Error: Unknown command '" << cmd << "'. Run 'sudoku --help' for usage.\n";
    return 1;
}
