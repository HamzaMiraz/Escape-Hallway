#pragma once

// A tile coordinate on the grid (row = y, col = x).
struct Position {
    int row = 0;
    int col = 0;

    constexpr Position() = default;
    constexpr Position(int r, int c) : row(r), col(c) {}
};

constexpr bool operator==(const Position& a, const Position& b) {
    return a.row == b.row && a.col == b.col;
}

constexpr bool operator!=(const Position& a, const Position& b) {
    return !(a == b);
}

constexpr Position operator+(const Position& a, const Position& b) {
    return Position(a.row + b.row, a.col + b.col);
}

// Ordering so Position can be used as a key in std::map / std::set.
constexpr bool operator<(const Position& a, const Position& b) {
    return a.row != b.row ? a.row < b.row : a.col < b.col;
}

// The four legal step directions. No diagonals.
namespace Direction {
inline constexpr Position Up{-1, 0};
inline constexpr Position Down{1, 0};
inline constexpr Position Left{0, -1};
inline constexpr Position Right{0, 1};

// Fixed order. BFS and the ghost AI use it, so ghost moves are predictable.
inline constexpr Position All[4] = {Up, Down, Left, Right};
}  // namespace Direction
