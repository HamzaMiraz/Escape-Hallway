#pragma once

// RealTime: ghosts move on a timer, whether or not the player presses a key.
// TurnBased: classic mode, ghosts move only after each player move.
enum class GameMode { RealTime, TurnBased };
