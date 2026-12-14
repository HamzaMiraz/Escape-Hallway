#pragma once

#include "Position.h"

#include <filesystem>
#include <string>
#include <vector>

// What a map cell is made of. Entities (player, ghosts) are stored separately.
enum class Tile { Wall, Floor, Door };

// A ghost start position read from the map file ('G' or 'W').
struct GhostSpawn {
    Position position;
    char type;
};

// The level grid: loading, validation and tile queries.
class Map {
public:
    // Loads and validates a level file. On failure returns false and fills 'error'.
    bool loadFromFile(const std::filesystem::path& path, std::string& error);

    // Same as loadFromFile, but from lines already in memory.
    bool loadFromLines(const std::vector<std::string>& lines, std::string& error);

    int rows() const { return rows_; }
    int cols() const { return cols_; }

    bool inBounds(Position p) const;
    bool isWalkable(Position p) const;  // inside the grid and not a wall
    bool isDoor(Position p) const;
    Tile tileAt(Position p) const;      // out-of-bounds counts as Wall

    Position playerStart() const { return playerStart_; }
    const std::vector<GhostSpawn>& ghostSpawns() const { return ghostSpawns_; }
    const std::vector<Position>& doors() const { return doors_; }

private:
    bool parse(const std::vector<std::string>& lines, std::string& error);
    bool validate(std::string& error) const;

    std::vector<std::vector<Tile>> tiles_;
    int rows_ = 0;
    int cols_ = 0;
    int playerCount_ = 0;
    Position playerStart_;
    std::vector<GhostSpawn> ghostSpawns_;
    std::vector<Position> doors_;
};
