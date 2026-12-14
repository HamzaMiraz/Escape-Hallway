#include "Ghost.h"

#include "ChaserGhost.h"
#include "Map.h"
#include "Pathfinding.h"
#include "WandererGhost.h"

#include <vector>

std::unique_ptr<Ghost> Ghost::create(char type, Position start) {
    switch (type) {
        case 'G': return std::make_unique<ChaserGhost>(start);
        case 'W': return std::make_unique<WandererGhost>(start);
        default: return nullptr;
    }
}

Position Ghost::chaseStep(const Map& map, Position playerPos, std::mt19937& rng) const {
    const std::optional<Position> step = Pathfinding::nextStep(map, position_, playerPos);
    if (!step) {
        return randomStep(map, rng);  // the player can't be reached: roam instead
    }
    return *step;
}

Position Ghost::randomStep(const Map& map, std::mt19937& rng) const {
    std::vector<Position> options;
    for (const Position& dir : Direction::All) {
        const Position next = position_ + dir;
        if (map.isWalkable(next)) {
            options.push_back(next);
        }
    }
    if (options.empty()) {
        return position_;
    }
    std::uniform_int_distribution<std::size_t> pick(0, options.size() - 1);
    return options[pick(rng)];
}
