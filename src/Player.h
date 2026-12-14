#pragma once

#include "Entity.h"

class Map;

class Player : public Entity {
public:
    explicit Player(Position start = Position());

    // Moves one tile in 'direction' if that tile can be walked on.
    // Returns false (and does not move) for walls or the grid edge.
    bool tryMove(const Map& map, Position direction);
};
