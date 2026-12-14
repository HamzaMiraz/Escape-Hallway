#pragma once

#include "Position.h"

// Base class for everything that stands on the grid.
class Entity {
public:
    Entity(Position position, char symbol) : position_(position), symbol_(symbol) {}
    virtual ~Entity() = default;

    Position position() const { return position_; }
    void setPosition(Position position) { position_ = position; }
    char symbol() const { return symbol_; }

protected:
    Position position_;
    char symbol_;
};
