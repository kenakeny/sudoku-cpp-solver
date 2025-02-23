#pragma once

#include <array>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sudoku {

inline constexpr uint16_t kAllDigitsMask = 0x01FFu; // Bits 0..8 represent digits 1..9.

class Board {
public:
    static constexpr int kSize = 9;
    static constexpr int kCells = 81;

    Board() = default;

    static constexpr int boxIndex(int row, int col) noexcept {
        return (row / 3) * 3 + (col / 3);
    }

    static constexpr int cellIndex(int row, int col) noexcept {
        return row * kSize + col;
    }

    static constexpr uint16_t digitBit(int digit) noexcept {
        return static_cast<uint16_t>(1u << (digit - 1));
    }

    static constexpr bool isValidCoord(int row, int col) noexcept {
        return row >= 0 && row < kSize && col >= 0 && col < kSize;
    }

    static std::optional<Board> fromString(std::string_view input, std::string* error = nullptr);
    static std::optional<Board> fromFile(const std::string& path, std::string* error = nullptr);

    uint8_t get(int row, int col) const;
    uint8_t getUnchecked(int idx) const noexcept { return cells_[idx]; }

    // Places digit (1..9) or clears cell (0). Returns false without modifying the board on conflict/bounds error.
    bool set(int row, int col, int digit);
    bool clear(int row, int col);

    bool canPlace(int row, int col, int digit) const noexcept;
    uint16_t candidates(int row, int col) const noexcept;
    uint16_t candidatesUnchecked(int row, int col) const noexcept {
        return static_cast<uint16_t>(
            kAllDigitsMask & ~(rowMask_[row] | colMask_[col] | boxMask_[boxIndex(row, col)]));
    }
    std::vector<int> candidateList(int row, int col) const;

    uint16_t rowMask(int row) const noexcept { return rowMask_[row]; }
    uint16_t colMask(int col) const noexcept { return colMask_[col]; }
    uint16_t boxMask(int box) const noexcept { return boxMask_[box]; }

    // Fast unchecked helpers for solver backtracking (caller guarantees empty cell & legal bit).
    void placeUnchecked(int row, int col, int digit, uint16_t bit) noexcept {
        const int idx = cellIndex(row, col);
        cells_[idx] = static_cast<uint8_t>(digit);
        rowMask_[row] |= bit;
        colMask_[col] |= bit;
        boxMask_[boxIndex(row, col)] |= bit;
        --emptyCount_;
    }

    void removeUnchecked(int row, int col, uint16_t bit) noexcept {
        const int idx = cellIndex(row, col);
        cells_[idx] = 0;
        const uint16_t inv = static_cast<uint16_t>(~bit);
        rowMask_[row] &= inv;
        colMask_[col] &= inv;
        boxMask_[boxIndex(row, col)] &= inv;
        ++emptyCount_;
    }

    int emptyCount() const noexcept { return emptyCount_; }
    int clueCount() const noexcept { return kCells - emptyCount_; }
    bool isComplete() const noexcept { return emptyCount_ == 0 && isValid(); }
    bool isValid() const noexcept;

    bool operator==(const Board& other) const noexcept { return cells_ == other.cells_; }
    bool operator!=(const Board& other) const noexcept { return cells_ != other.cells_; }

    std::string toString(char emptyChar = '.') const;
    std::string toPrettyString(bool unicode = true, bool showCoords = true) const;
    void prettyPrint(std::ostream& os, bool unicode = true, bool showCoords = true) const;

private:
    std::array<uint8_t, kCells> cells_{};
    uint16_t rowMask_[kSize]{};
    uint16_t colMask_[kSize]{};
    uint16_t boxMask_[kSize]{};
    int emptyCount_ = kCells;
};

} // namespace sudoku
