#include "Player.h"

#include "Map.h"

Player::Player(Position start) : Entity(start, '@') {}

bool Player::tryMove(const Map& map, Position direction) {
    const Position target = position_ + direction;
    if (!map.isWalkable(target)) {
        return false;
    }
    position_ = target;
    return true;
}
