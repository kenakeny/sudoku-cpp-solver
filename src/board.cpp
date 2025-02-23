#include "board.hpp"

#include <bit>
#include <fstream>
#include <ostream>
#include <sstream>
#include <stdexcept>

namespace sudoku {

namespace {

void setError(std::string* error, const std::string& msg) {
    if (error != nullptr) {
        *error = msg;
    }
}

bool isWhitespace(unsigned char ch) noexcept {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' || ch == '\f';
}

bool isAsciiSeparator(unsigned char ch) noexcept {
    return ch == '|' || ch == '-' || ch == '+' || ch == '_' || ch == '=';
}

// Skips UTF-8 encoded Unicode box-drawing characters (U+2500..U+257F).
bool isUtf8BoxDrawing(std::string_view input, size_t pos) noexcept {
    if (pos + 2 >= input.size()) {
        return false;
    }
    const unsigned char b0 = static_cast<unsigned char>(input[pos]);
    const unsigned char b1 = static_cast<unsigned char>(input[pos + 1]);
    const unsigned char b2 = static_cast<unsigned char>(input[pos + 2]);
    return b0 == 0xE2 && (b1 == 0x94 || b1 == 0x95) && b2 >= 0x80 && b2 <= 0xBF;
}

} // namespace

std::optional<Board> Board::fromString(std::string_view input, std::string* error) {
    Board board;
    int count = 0;

    for (size_t i = 0; i < input.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(input[i]);

        if (ch == '#') {
            while (i < input.size() && input[i] != '\n') {
                ++i;
            }
            continue;
        }
        if (isWhitespace(ch) || isAsciiSeparator(ch)) {
            continue;
        }
        if (isUtf8BoxDrawing(input, i)) {
            i += 2;
            continue;
        }

        int digit = -1;
        if (ch == '0' || ch == '.') {
            digit = 0;
        } else if (ch >= '1' && ch <= '9') {
            digit = static_cast<int>(ch - '0');
        } else {
            setError(error, std::string("Invalid character '") + static_cast<char>(ch) +
                                "' at offset " + std::to_string(i) + ".");
            return std::nullopt;
        }

        if (count >= kCells) {
            setError(error, "Input contains more than 81 cells.");
            return std::nullopt;
        }

        const int row = count / kSize;
        const int col = count % kSize;
        if (digit != 0 && !board.set(row, col, digit)) {
            setError(error, "Conflicting digit " + std::to_string(digit) +
                                " at row " + std::to_string(row + 1) +
                                ", col " + std::to_string(col + 1) + ".");
            return std::nullopt;
        }
        ++count;
    }

    if (count != kCells) {
        setError(error, "Expected 81 cells, got " + std::to_string(count) + ".");
        return std::nullopt;
    }

    return board;
}

std::optional<Board> Board::fromFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file.is_open()) {
        setError(error, "Unable to open file: " + path);
        return std::nullopt;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    return fromString(buffer.str(), error);
}

uint8_t Board::get(int row, int col) const {
    if (!isValidCoord(row, col)) {
        throw std::out_of_range("Board coordinate out of range (expected 0..8).");
    }
    return cells_[cellIndex(row, col)];
}

bool Board::set(int row, int col, int digit) {
    if (!isValidCoord(row, col) || digit < 0 || digit > kSize) {
        return false;
    }
    if (digit == 0) {
        return clear(row, col);
    }

    const int idx = cellIndex(row, col);
    const uint8_t old = cells_[idx];
    if (old == digit) {
        return true;
    }

    const int box = boxIndex(row, col);
    const uint16_t bit = digitBit(digit);
    // Checking before removing old is safe because old != digit, so old's bit cannot collide with bit.
    if (((rowMask_[row] | colMask_[col] | boxMask_[box]) & bit) != 0) {
        return false;
    }

    if (old != 0) {
        removeUnchecked(row, col, digitBit(old));
    }
    placeUnchecked(row, col, digit, bit);
    return true;
}

bool Board::clear(int row, int col) {
    if (!isValidCoord(row, col)) {
        return false;
    }
    const int idx = cellIndex(row, col);
    const uint8_t old = cells_[idx];
    if (old != 0) {
        removeUnchecked(row, col, digitBit(old));
    }
    return true;
}

bool Board::canPlace(int row, int col, int digit) const noexcept {
    if (!isValidCoord(row, col) || digit < 1 || digit > kSize) {
        return false;
    }
    if (cells_[cellIndex(row, col)] != 0) {
        return false;
    }
    return (candidatesUnchecked(row, col) & digitBit(digit)) != 0;
}

uint16_t Board::candidates(int row, int col) const noexcept {
    if (!isValidCoord(row, col) || cells_[cellIndex(row, col)] != 0) {
        return 0;
    }
    return candidatesUnchecked(row, col);
}

std::vector<int> Board::candidateList(int row, int col) const {
    std::vector<int> result;
    uint16_t mask = candidates(row, col);
    while (mask != 0) {
        const int bitIdx = std::countr_zero(mask);
        result.push_back(bitIdx + 1);
        mask &= static_cast<uint16_t>(mask - 1);
    }
    return result;
}

bool Board::isValid() const noexcept {
    uint16_t rows[kSize]{};
    uint16_t cols[kSize]{};
    uint16_t boxes[kSize]{};
    int empties = 0;

    for (int r = 0; r < kSize; ++r) {
        for (int c = 0; c < kSize; ++c) {
            const uint8_t val = cells_[cellIndex(r, c)];
            if (val == 0) {
                ++empties;
                continue;
            }
            if (val > kSize) {
                return false;
            }
            const uint16_t bit = digitBit(val);
            const int b = boxIndex(r, c);
            if (((rows[r] | cols[c] | boxes[b]) & bit) != 0) {
                return false;
            }
            rows[r] |= bit;
            cols[c] |= bit;
            boxes[b] |= bit;
        }
    }

    if (empties != emptyCount_) {
        return false;
    }
    for (int i = 0; i < kSize; ++i) {
        if (rows[i] != rowMask_[i] || cols[i] != colMask_[i] || boxes[i] != boxMask_[i]) {
            return false;
        }
    }
    return true;
}

std::string Board::toString(char emptyChar) const {
    std::string out;
    out.reserve(kCells);
    for (uint8_t val : cells_) {
        out.push_back(val == 0 ? emptyChar : static_cast<char>('0' + val));
    }
    return out;
}

std::string Board::toPrettyString(bool unicode, bool showCoords) const {
    const std::string_view hSeg = unicode ? "───────" : "-------";
    const std::string_view topL = unicode ? "┌" : "+";
    const std::string_view topM = unicode ? "┬" : "+";
    const std::string_view topR = unicode ? "┐" : "+";
    const std::string_view midL = unicode ? "├" : "+";
    const std::string_view midM = unicode ? "┼" : "+";
    const std::string_view midR = unicode ? "┤" : "+";
    const std::string_view botL = unicode ? "└" : "+";
    const std::string_view botM = unicode ? "┴" : "+";
    const std::string_view botR = unicode ? "┘" : "+";
    const std::string_view vBar = unicode ? "│" : "|";
    const std::string_view indent = showCoords ? "  " : "";

    auto appendBorder = [&](std::ostringstream& oss,
                            std::string_view left,
                            std::string_view mid,
                            std::string_view right) {
        oss << indent << left << hSeg << mid << hSeg << mid << hSeg << right << '\n';
    };

    std::ostringstream oss;
    if (showCoords) {
        oss << "    1 2 3   4 5 6   7 8 9\n";
    }
    appendBorder(oss, topL, topM, topR);

    for (int r = 0; r < kSize; ++r) {
        if (showCoords) {
            oss << (r + 1) << ' ';
        }
        oss << vBar;
        for (int c = 0; c < kSize; ++c) {
            const uint8_t val = cells_[cellIndex(r, c)];
            oss << ' ' << (val == 0 ? '.' : static_cast<char>('0' + val));
            if (c % 3 == 2) {
                oss << ' ' << vBar;
            }
        }
        oss << '\n';
        if (r == 2 || r == 5) {
            appendBorder(oss, midL, midM, midR);
        }
    }
    appendBorder(oss, botL, botM, botR);
    return oss.str();
}

void Board::prettyPrint(std::ostream& os, bool unicode, bool showCoords) const {
    os << toPrettyString(unicode, showCoords);
}

} // namespace sudoku
