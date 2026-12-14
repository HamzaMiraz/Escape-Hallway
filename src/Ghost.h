#pragma once

#include "Entity.h"

#include <memory>
#include <random>
#include <string>

class Map;

// Abstract ghost. Each ghost type decides where to go via nextMove().
class Ghost : public Entity {
public:
    Ghost(Position start, char symbol) : Entity(start, symbol) {}

    // The tile this ghost wants to step to this turn (its own tile = wait).
    // The game checks that no other ghost is already there.
    virtual Position nextMove(const Map& map, Position playerPos, std::mt19937& rng) const = 0;

    virtual std::string typeName() const = 0;

    // Builds the right ghost for a map symbol ('G' or 'W'), or nullptr.
    static std::unique_ptr<Ghost> create(char type, Position start);

protected:
    // Next step on the shortest path to the player; random if there is none.
    Position chaseStep(const Map& map, Position playerPos, std::mt19937& rng) const;

    // A random walkable neighbour, or the current tile if boxed in.
    Position randomStep(const Map& map, std::mt19937& rng) const;
};
