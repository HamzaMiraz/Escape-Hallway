#pragma once

#include "GameMode.h"

#include <memory>
#include <string>
#include <vector>

class Map;
class Player;
class Ghost;
class ScoreManager;

// Everything shown in the status bar under the map.
struct HudInfo {
    GameMode mode = GameMode::RealTime;
    int level = 1;
    int levelCount = 1;
    int turn = 0;           // player moves
    int elapsedMs = 0;      // real-time mode clock
    int ghostCount = 0;
    int closestGhost = -1;  // BFS steps, -1 = no ghost can reach the player
    int best = 0;           // record for this level and mode, 0 = none yet
    std::string message;
};

// How the board is drawn: during play, after an escape, or after being caught.
enum class BoardState { Playing, Escaped, Caught };

// All terminal output: screen clearing, ANSI colors, the map and every menu.
class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void drawTitle();
    void drawMainMenu(GameMode mode);
    void drawHowToPlay();
    void drawHighScores(const ScoreManager& scores, int levelCount);
    void drawLevelSelect(const ScoreManager& scores, int levelCount, GameMode mode);
    void drawGame(const Map& map, const Player& player,
                  const std::vector<std::unique_ptr<Ghost>>& ghosts, const HudInfo& hud,
                  BoardState state = BoardState::Playing);

    // Panels printed under the final board (no screen clear).
    void drawWinPanel(GameMode mode, int score, int moves, int previousBest, bool newRecord,
                      bool lastLevel);
    void drawLosePanel();

    void drawError(const std::string& message);
    void drawGoodbye();

private:
    std::string paint(const std::string& text, const char* color) const;
    std::string logo() const;
    std::string tagline() const;
    void present(const std::string& frame, bool inPlace = false);  // clear the screen, print a frame
    void append(const std::string& text);    // print below the current frame

    bool ansi_ = false;    // ANSI escape codes (colors, cursor) are available
    bool console_ = true;  // output is a real terminal, not a pipe or file
};
