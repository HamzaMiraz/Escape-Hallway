#include "WandererGhost.h"

WandererGhost::WandererGhost(Position start) : Ghost(start, 'W') {}

Position WandererGhost::nextMove(const Map& map, Position playerPos, std::mt19937& rng) const {
    std::bernoulli_distribution chase(0.5);
    return chase(rng) ? chaseStep(map, playerPos, rng) : randomStep(map, rng);
}
