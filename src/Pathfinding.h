#pragma once

#include "Position.h"

#include <optional>
#include <vector>

class Map;

// distance[row][col] = number of steps from the BFS source, or Unreachable.
using DistanceGrid = std::vector<std::vector<int>>;

// Breadth-first search on the 4-connected grid. Walls block, doors don't.
namespace Pathfinding {

constexpr int Unreachable = -1;

// Distance from 'source' to every tile.
DistanceGrid distancesFrom(const Map& map, Position source);

// Looks up a distance; returns Unreachable for tiles outside the grid.
int distanceAt(const DistanceGrid& grid, Position p);

// Shortest path length from 'from' to 'to', or Unreachable.
int distance(const Map& map, Position from, Position to);

// The first tile on a shortest path from 'from' to 'to'.
// Returns 'from' when already there, std::nullopt when no path exists.
std::optional<Position> nextStep(const Map& map, Position from, Position to);

}  // namespace Pathfinding
