#pragma once

#include "GameMode.h"

#include <filesystem>
#include <map>

// Best result per level and mode, kept in a small text file.
//   Turn-based: fewest turns.          Real-time: fastest time in milliseconds.
// Lower is better in both.
class ScoreManager {
public:
    explicit ScoreManager(std::filesystem::path file);

    // Reads the file, or creates an empty one if it does not exist.
    void load();
    bool save() const;

    // Best score for a level, or 0 if the level has never been beaten in that mode.
    int best(GameMode mode, int level) const;

    // Records a finished run. Returns true if it is a new record (and saves it).
    bool submit(GameMode mode, int level, int score);

private:
    std::map<int, int>& table(GameMode mode);
    const std::map<int, int>& table(GameMode mode) const;

    std::filesystem::path file_;
    std::map<int, int> bestTurns_;   // level -> fewest turns (turn-based)
    std::map<int, int> bestTimeMs_;  // level -> fastest time (real-time)
};
