#include "Pathfinding.h"

#include "Map.h"

#include <queue>

namespace Pathfinding {

DistanceGrid distancesFrom(const Map& map, Position source) {
    DistanceGrid dist(map.rows(), std::vector<int>(map.cols(), Unreachable));
    if (!map.isWalkable(source)) {
        return dist;
    }

    // BFS reaches tiles in order of distance, so the first time a tile is
    // reached is along a shortest path. Each tile gets distance = parent + 1.
    std::queue<Position> frontier;
    dist[source.row][source.col] = 0;
    frontier.push(source);

    while (!frontier.empty()) {
        const Position current = frontier.front();
        frontier.pop();
        const int nextDistance = dist[current.row][current.col] + 1;

        for (const Position& dir : Direction::All) {
            const Position next = current + dir;
            if (!map.isWalkable(next) || dist[next.row][next.col] != Unreachable) {
                continue;  // wall, outside the grid, or already visited
            }
            dist[next.row][next.col] = nextDistance;
            frontier.push(next);
        }
    }
    return dist;
}

int distanceAt(const DistanceGrid& grid, Position p) {
    if (p.row < 0 || p.row >= static_cast<int>(grid.size())) return Unreachable;
    if (p.col < 0 || p.col >= static_cast<int>(grid[p.row].size())) return Unreachable;
    return grid[p.row][p.col];
}

int distance(const Map& map, Position from, Position to) {
    return distanceAt(distancesFrom(map, to), from);
}

std::optional<Position> nextStep(const Map& map, Position from, Position to) {
    // Search backwards from the target. Each tile then knows its distance to
    // the target, and the best step is any neighbour one step closer.
    const DistanceGrid toTarget = distancesFrom(map, to);
    const int current = distanceAt(toTarget, from);

    if (current == Unreachable) return std::nullopt;
    if (current == 0) return from;

    for (const Position& dir : Direction::All) {
        const Position neighbour = from + dir;
        if (distanceAt(toTarget, neighbour) == current - 1) {
            return neighbour;
        }
    }
    return std::nullopt;  // never reached on a consistent grid
}

}  // namespace Pathfinding
