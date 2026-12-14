#pragma once

#include "Ghost.h"

// 'W': each turn, 50% chance to chase like a ChaserGhost and 50% chance to
// step in a random direction.
class WandererGhost : public Ghost {
public:
    explicit WandererGhost(Position start);

    Position nextMove(const Map& map, Position playerPos, std::mt19937& rng) const override;
    std::string typeName() const override { return "Wanderer"; }
};
