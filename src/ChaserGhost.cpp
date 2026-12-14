#include "ChaserGhost.h"

ChaserGhost::ChaserGhost(Position start) : Ghost(start, 'G') {}

Position ChaserGhost::nextMove(const Map& map, Position playerPos, std::mt19937& rng) const {
    return chaseStep(map, playerPos, rng);
}
