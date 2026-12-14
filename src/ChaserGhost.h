#pragma once

#include "Ghost.h"

// 'G': always takes the next step on the shortest path to the player.
class ChaserGhost : public Ghost {
public:
    explicit ChaserGhost(Position start);

    Position nextMove(const Map& map, Position playerPos, std::mt19937& rng) const override;
    std::string typeName() const override { return "Chaser"; }
};
