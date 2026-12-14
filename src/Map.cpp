#include "Map.h"

#include "Pathfinding.h"

#include <fstream>

bool Map::loadFromFile(const std::filesystem::path& path, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = "Could not open map file: " + path.u8string();
        return false;
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();  // file saved with Windows line endings
        }
        lines.push_back(line);
    }
    // Ignore blank lines at the end of the file.
    while (!lines.empty() && lines.back().empty()) {
        lines.pop_back();
    }

    if (!loadFromLines(lines, error)) {
        error = path.filename().u8string() + ": " + error;
        return false;
    }
    return true;
}

bool Map::loadFromLines(const std::vector<std::string>& lines, std::string& error) {
    return parse(lines, error) && validate(error);
}

// Turns the text lines into tiles and records start positions.
bool Map::parse(const std::vector<std::string>& lines, std::string& error) {
    tiles_.clear();
    ghostSpawns_.clear();
    doors_.clear();
    playerCount_ = 0;
    rows_ = static_cast<int>(lines.size());
    cols_ = rows_ > 0 ? static_cast<int>(lines[0].size()) : 0;

    if (rows_ == 0 || cols_ == 0) {
        error = "the map is empty.";
        return false;
    }

    for (int r = 0; r < rows_; ++r) {
        const std::string& text = lines[r];
        if (static_cast<int>(text.size()) != cols_) {
            error = "the map is not rectangular (row " + std::to_string(r + 1) + " has " +
                    std::to_string(text.size()) + " columns, expected " +
                    std::to_string(cols_) + ").";
            return false;
        }

        std::vector<Tile> row;
        row.reserve(text.size());
        for (int c = 0; c < cols_; ++c) {
            const char symbol = text[c];
            const Position here(r, c);
            switch (symbol) {
                case '#': row.push_back(Tile::Wall); break;
                case '.':
                case ' ': row.push_back(Tile::Floor); break;
                case 'D':
                    row.push_back(Tile::Door);
                    doors_.push_back(here);
                    break;
                case 'P':
                    row.push_back(Tile::Floor);
                    playerStart_ = here;
                    ++playerCount_;
                    break;
                case 'G':
                case 'W':
                    row.push_back(Tile::Floor);
                    ghostSpawns_.push_back({here, symbol});
                    break;
                default:
                    error = std::string("unknown tile '") + symbol + "' at row " +
                            std::to_string(r + 1) + ", column " + std::to_string(c + 1) + ".";
                    return false;
            }
        }
        tiles_.push_back(std::move(row));
    }
    return true;
}

// Checks the rules every playable level must follow.
bool Map::validate(std::string& error) const {
    if (playerCount_ != 1) {
        error = "the map needs exactly one player 'P' (found " +
                std::to_string(playerCount_) + ").";
        return false;
    }
    if (ghostSpawns_.empty()) {
        error = "the map needs at least one ghost ('G' or 'W').";
        return false;
    }
    if (doors_.empty()) {
        error = "the map needs at least one exit door 'D'.";
        return false;
    }

    // BFS from the player: at least one door must be reachable.
    const DistanceGrid fromPlayer = Pathfinding::distancesFrom(*this, playerStart_);
    for (const Position& door : doors_) {
        if (Pathfinding::distanceAt(fromPlayer, door) != Pathfinding::Unreachable) {
            return true;
        }
    }
    error = "no exit door can be reached from the player's start.";
    return false;
}

bool Map::inBounds(Position p) const {
    return p.row >= 0 && p.row < rows_ && p.col >= 0 && p.col < cols_;
}

Tile Map::tileAt(Position p) const {
    return inBounds(p) ? tiles_[p.row][p.col] : Tile::Wall;
}

bool Map::isWalkable(Position p) const {
    return tileAt(p) != Tile::Wall;
}

bool Map::isDoor(Position p) const {
    return tileAt(p) == Tile::Door;
}
