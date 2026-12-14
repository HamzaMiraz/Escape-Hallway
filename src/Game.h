#pragma once

#include "GameMode.h"
#include "Ghost.h"
#include "Input.h"
#include "Map.h"
#include "Player.h"
#include "Renderer.h"
#include "ScoreManager.h"

#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <vector>

// Owns the menus, the level progression and the game loops.
class Game {
public:
    explicit Game(std::filesystem::path gameDirectory);

    // Title screen, then the main menu until the player picks Exit.
    void run();

private:
    enum class LevelResult { Won, Lost, Quit, LoadError };
    enum class MoveResult { Continue, Blocked, Won, Lost };

    // Menus and screens
    void selectLevel();
    void playFrom(int level);
    bool askNextLevel(int level, int previousBest);  // true = play the next level
    bool askRetry();                                 // true = retry this level

    // One level
    LevelResult playLevel(int level);
    LevelResult runRealTime();
    LevelResult runTurnBased();
    bool loadLevel(int level, std::string& error);
    void resetLevel();

    // Rules shared by both modes
    MoveResult movePlayer(Position direction);
    bool moveGhosts(Position playerFrom);  // returns true if a ghost caught the player
    bool isGhostAt(Position p) const;
    int closestGhostDistance() const;
    int score() const;  // turns (turn-based) or milliseconds (real-time)
    void drawBoard(const std::string& message, BoardState state = BoardState::Playing);

    int countLevels() const;
    std::filesystem::path levelPath(int level) const;

    std::filesystem::path directory_;
    Renderer renderer_;
    ScoreManager scores_;
    std::mt19937 rng_;
    GameMode mode_ = GameMode::RealTime;

    int levelCount_ = 0;
    int level_ = 1;
    int turn_ = 0;       // player moves made in this attempt
    int elapsedMs_ = 0;  // real-time mode: time spent in this attempt
    Map map_;
    Player player_;
    std::vector<std::unique_ptr<Ghost>> ghosts_;
};
