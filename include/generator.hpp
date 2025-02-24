#pragma once

#include "board.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace sudoku {

enum class Difficulty {
    Easy,
    Medium,
    Hard,
    Expert
};

std::string_view difficultyToString(Difficulty difficulty) noexcept;
std::optional<Difficulty> parseDifficulty(std::string_view text) noexcept;

class Generator {
public:
    static Board generate(Difficulty difficulty, uint64_t seed);
    static Board generate(Difficulty difficulty);
    static uint64_t randomSeed();
};

} // namespace sudoku
